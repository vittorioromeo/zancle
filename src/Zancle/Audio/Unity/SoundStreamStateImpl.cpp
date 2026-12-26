// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Audio/Priv/SoundStreamStateImpl.hpp"

#include "Zancle/Audio/ChannelMap.hpp"
#include "Zancle/Audio/PlaybackDevice.hpp"
#include "Zancle/Audio/Priv/MiniaudioUtils.hpp"
#include "Zancle/Audio/Priv/SoundBase.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/Concurrency/Atomic.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Math/MinMax.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/Memcpy.hpp"
#include "Zancle/Base/SizeT.hpp"

#include <miniaudio.h>


namespace za::priv
{
////////////////////////////////////////////////////////////
// The `Internals` struct IS the miniaudio data source: it has
// `soundBase` as its first member (whose first member is
// `ma_data_source_base`). This lets the miniaudio callbacks
// cast the `ma_data_source*` they receive back to `Internals*`.
//
// Its destructor calls `soundBase.uninitSound()` first --
// draining the audio thread -- before `sampleBuffer` and
// other members die. `SoundStreamState<State>`'s own destructor
// additionally calls `detachFromEngineAndDrain()` before
// `State` dies (which lives in `SoundStreamState<State>`, not
// here), so the audio callback never touches freed memory.
////////////////////////////////////////////////////////////
struct SoundStreamStateImpl::Internals
{
    ////////////////////////////////////////////////////////////
    MiniaudioUtils::SoundBase soundBase; //!< MUST be first member

    ////////////////////////////////////////////////////////////
    ChannelMap          channelMap;
    unsigned int        sampleRate{};
    za::Vector<za::I16> sampleBuffer;
    za::SizeT           sampleBufferCursor{};
    za::U64             samplesProcessed{};
    za::Atomic<za::U64> publishedFrame{0u};
    za::Atomic<bool>    streaming{true};

    ////////////////////////////////////////////////////////////
    void*                         statePtr; //!< Opaque pointer to the `State` owned by `SoundStreamState<State>`
    SoundStreamStateImplCallbacks callbacks;

    ////////////////////////////////////////////////////////////
    explicit Internals(PlaybackDevice&                      thePlaybackDevice,
                       const ChannelMap&                    theChannelMap, // NOLINT(modernize-pass-by-value)
                       const unsigned int                   theSampleRate,
                       void* const                          theStatePtr,
                       const SoundStreamStateImplCallbacks& theCallbacks) :
        soundBase(thePlaybackDevice, &vtable, theChannelMap),
        channelMap(theChannelMap),
        sampleRate(theSampleRate),
        statePtr(theStatePtr),
        callbacks(theCallbacks)
    {
        if (!soundBase.initialize(&onEnd))
            priv::errMsg("Failed to initialize sound base");
    }

    ////////////////////////////////////////////////////////////
    ~Internals()
    {
        // Drain audio thread BEFORE `sampleBuffer`/etc. die. The
        // owning `SoundStreamState<State>` has already drained via
        // `detachFromEngineAndDrain()`, so this is idempotent.
        soundBase.uninitSound();
    }

    Internals(const Internals&)            = delete;
    Internals& operator=(const Internals&) = delete;
    Internals(Internals&&)                 = delete;
    Internals& operator=(Internals&&)      = delete;

    ////////////////////////////////////////////////////////////
    static void onEnd(void* const userData, ma_sound* const soundPtr)
    {
        auto& internals = *static_cast<Internals*>(userData);
        internals.streaming.storeRelease(true);

        if (const ma_result result = ma_sound_seek_to_pcm_frame(soundPtr, 0u); result != MA_SUCCESS)
            MiniaudioUtils::fail("seek sound to frame 0", result);
    }

    ////////////////////////////////////////////////////////////
    [[nodiscard]] static ma_result read(ma_data_source* const dataSource,
                                        void* const           framesOut,
                                        const ma_uint64       frameCount,
                                        ma_uint64* const      framesRead)
    {
        auto& internals = *static_cast<Internals*>(dataSource);

        // Fill the buffer by asking the state for a chunk. The state
        // writes directly into `internals.sampleBuffer` -- no pointer
        // to derived-class memory ever escapes.
        if (internals.sampleBuffer.empty() && internals.streaming.loadAcquire())
        {
            const bool keepStreaming = internals.callbacks.onGetData(internals.statePtr, internals.sampleBuffer);
            internals.streaming.storeRelease(keepStreaming);

            internals.sampleBufferCursor = 0;
        }

        if (internals.sampleBuffer.empty())
        {
            if (internals.callbacks.silenceOnStarvation && internals.streaming.loadAcquire())
            {
                ma_silence_pcm_frames(framesOut,
                                      frameCount,
                                      ma_format_s16,
                                      static_cast<ma_uint32>(internals.channelMap.getSize()));
                *framesRead = frameCount;
                return MA_SUCCESS;
            }

            *framesRead = 0;
            return MA_SUCCESS;
        }

        const auto channelCount = internals.channelMap.getSize();

        *framesRead = za::min(frameCount,
                              static_cast<ma_uint64>(
                                  (internals.sampleBuffer.size() - internals.sampleBufferCursor) / channelCount));

        const auto sampleCount = *framesRead * channelCount;

        ZA_MEMCPY(framesOut,
                  internals.sampleBuffer.data() + internals.sampleBufferCursor,
                  static_cast<za::SizeT>(sampleCount) * sizeof(internals.sampleBuffer[0]));

        internals.sampleBufferCursor += static_cast<za::SizeT>(sampleCount);
        internals.samplesProcessed += sampleCount;

        if (internals.sampleBufferCursor >= internals.sampleBuffer.size())
        {
            internals.sampleBuffer.clear();
            internals.sampleBufferCursor = 0;

            // Streaming has ended -- ask the state whether we should loop.
            // `onLoop` returning nullopt stops playback; a valid sample
            // position resumes from there.
            if (!internals.streaming.loadAcquire())
            {
                if (const za::Optional seekPositionAfterLoop = internals.callbacks.onLoop(internals.statePtr))
                {
                    internals.streaming.storeRelease(true);
                    internals.samplesProcessed = *seekPositionAfterLoop;
                }
            }
        }

        internals.publishedFrame.storeRelease(internals.samplesProcessed / channelCount);
        return MA_SUCCESS;
    }

    ////////////////////////////////////////////////////////////
    [[nodiscard]] static ma_result seek(ma_data_source* const dataSource, const ma_uint64 frameIndex)
    {
        auto& internals = *static_cast<Internals*>(dataSource);
        ZA_ASSERT(internals.sampleRate > 0u);

        const auto channelCount = internals.channelMap.getSize();
        ZA_ASSERT(channelCount > 0u);

        internals.streaming.storeRelease(true);

        internals.sampleBuffer.clear();
        internals.sampleBufferCursor = 0u;

        internals.samplesProcessed = frameIndex * channelCount;
        internals.publishedFrame.storeRelease(frameIndex);

        internals.callbacks.onSeek(internals.statePtr, MiniaudioUtils::framesToTime(frameIndex, internals.sampleRate));

        return MA_SUCCESS;
    }

    ////////////////////////////////////////////////////////////
    [[nodiscard]] static ma_result getFormat(
        ma_data_source* const dataSource,
        ma_format* const      outFormat,
        ma_uint32* const      outChannels,
        ma_uint32* const      outSampleRate,
        ma_channel* const,
        const za::SizeT)
    {
        const auto& internals = *static_cast<const Internals*>(dataSource);
        ZA_ASSERT(internals.sampleRate > 0u);

        const auto channelCount = internals.channelMap.getSize();
        ZA_ASSERT(channelCount > 0u);

        *outFormat     = ma_format_s16;
        *outChannels   = static_cast<ma_uint32>(channelCount);
        *outSampleRate = static_cast<ma_uint32>(internals.sampleRate);

        return MA_SUCCESS;
    }

    ////////////////////////////////////////////////////////////
    [[nodiscard]] static ma_result getCursor(ma_data_source* const dataSource, ma_uint64* const cursor)
    {
        auto& internals = *static_cast<Internals*>(dataSource);

        *cursor = internals.publishedFrame.loadAcquire();
        return MA_SUCCESS;
    }

    ////////////////////////////////////////////////////////////
    [[nodiscard]] static ma_result getLength(ma_data_source* const, ma_uint64* const length)
    {
        *length = 0;
        return MA_NOT_IMPLEMENTED;
    }

    ////////////////////////////////////////////////////////////
    [[nodiscard]] static ma_result setLooping(ma_data_source* const, const ma_bool32)
    {
        return MA_SUCCESS;
    }

    ////////////////////////////////////////////////////////////
    static inline constexpr ma_data_source_vtable vtable{read, seek, getFormat, getCursor, getLength, setLooping, 0u};
};


////////////////////////////////////////////////////////////
SoundStreamStateImpl::SoundStreamStateImpl(PlaybackDevice&                     playbackDevice,
                                           const ChannelMap&                   channelMap,
                                           const unsigned int                  sampleRate,
                                           void* const                         statePtr,
                                           const SoundStreamStateImplCallbacks callbacks) :
    m_internals(playbackDevice, channelMap, sampleRate, statePtr, callbacks)
{
    ZA_ASSERT(channelMap.getSize() > 0u);
    ZA_ASSERT(sampleRate > 0u);
}


////////////////////////////////////////////////////////////
SoundStreamStateImpl::~SoundStreamStateImpl() = default; // `Internals::~Internals` drains the audio thread


////////////////////////////////////////////////////////////
void SoundStreamStateImpl::setPlayingOffset(const Time playingOffset)
{
    auto& sound = m_internals->soundBase.getSound();
    ZA_ASSERT(sound.pDataSource != nullptr);
    ZA_ASSERT(sound.engineNode.pEngine != nullptr);

    // The mixer consumes seeks, discards buffered data and calls onSeek exactly once.
    MiniaudioUtils::requestSeek(sound, playingOffset);
}


////////////////////////////////////////////////////////////
void SoundStreamStateImpl::detachFromEngineAndDrain()
{
    m_internals->soundBase.uninitSound();
}


////////////////////////////////////////////////////////////
PlaybackDevice& SoundStreamStateImpl::getPlaybackDevice() const
{
    return *m_internals->soundBase.playbackDevice;
}


////////////////////////////////////////////////////////////
MiniaudioUtils::SoundBase& SoundStreamStateImpl::getSoundBase()
{
    return m_internals->soundBase;
}

} // namespace za::priv
