// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Audio/Music.hpp"

#include "Zancle/Audio/AudioSettings.hpp"
#include "Zancle/Audio/MusicReader.hpp"
#include "Zancle/Audio/PcmReadAhead.hpp"
#include "Zancle/Audio/Priv/MiniaudioSoundSource.hpp"
#include "Zancle/Audio/Priv/MiniaudioUtils.hpp"
#include "Zancle/Audio/Priv/SoundBase.hpp"
#include "Zancle/Audio/SoundStreamState.hpp"

#include "Zancle/Lifetime/LifetimeDependant.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/Concurrency/Atomic.hpp"
#include "Zancle/Concurrency/AtomicMutex.hpp"
#include "Zancle/Concurrency/LockGuard.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Math/MinMax.hpp"

#include "Zancle/Vocabulary/Optional.hpp"
#include "Zancle/Vocabulary/UniquePtr.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/SizeT.hpp"


namespace
{
////////////////////////////////////////////////////////////
[[nodiscard, gnu::always_inline, gnu::const]] inline constexpr za::Time samplesToTime(
    const unsigned int sampleRate,
    const unsigned int channelCount,
    const za::U64      samples)
{
    ZA_ASSERT(sampleRate > 0u);
    ZA_ASSERT(channelCount > 0u);

    return za::microseconds(static_cast<za::I64>((samples * 1'000'000u) / (channelCount * sampleRate)));
}


////////////////////////////////////////////////////////////
[[nodiscard, gnu::always_inline, gnu::const]] inline za::U64 timeToSamples(const unsigned int sampleRate,
                                                                           const unsigned int channelCount,
                                                                           const za::Time     position)
{
    return za::priv::MiniaudioUtils::timeToFrames(position, sampleRate) * channelCount;
}

} // namespace


namespace za
{
////////////////////////////////////////////////////////////
struct Music::Impl
{
    ////////////////////////////////////////////////////////////
    /// \brief State object owned by `SoundStreamState<MusicState>`
    ///
    /// Holds all the audio-thread-touched data. Its methods
    /// (`onGetData`/`onSeek`/`onLoop`) are invoked by the audio
    /// callback; the `SoundStream` template guarantees the state
    /// outlives any in-flight callback.
    ///
    ////////////////////////////////////////////////////////////
    struct MusicState
    {
        using Queue                               = priv::PcmReadAhead<MusicState>;
        static constexpr bool silenceOnStarvation = true;

        // Only the control and decoder threads access loopSpan. Never lock on the mixer.
        mutable AtomicMutex               loopMutex;
        Music::Span<za::U64>              loopSpan;
        MusicReader&                      original;
        MusicReader                       musicReader;
        const priv::MiniaudioSoundSource& source;
        Queue::Range                      last{};
        Atomic<bool>                      canReuseStart{true};
        za::UniquePtr<Queue>              queue; // Must stop decoding before destroying the reader

        explicit MusicState(MusicReader& reader, const priv::MiniaudioSoundSource& owner, za::U64 count) :
            loopSpan{0u, count},
            original(reader),
            musicReader(reader, za::PassKey<Music>{}),
            source(owner),
            queue(za::makeUnique<Queue>(*this))
        {
        }

        // Decoder thread. Split at loop boundaries and prefetch the loop start
        // without ever consulting the source or its audio node from this thread.
        Queue::Range decode(za::U64 offset, za::Vector<za::I16>& samples)
        {
            const auto loop = [&]
            {
                const LockGuard lock(loopMutex);
                return loopSpan;
            }();

            const auto end      = loop.offset + loop.length;
            const auto channels = musicReader.getChannelCount();
            const auto block    = za::max(musicReader.getSampleRate() / 25u, 1u) * channels;
            const za::SizeT count = offset < end ? static_cast<za::SizeT>(za::min<za::U64>(end - offset, block)) : block;

            samples.clear();
            samples.reserve(count);
            const auto [start, got] = musicReader.seekAndRead(offset, samples.data(), count);
            const auto whole        = got - got % channels;
            samples.unsafeSetSize(static_cast<za::SizeT>(whole));
            const auto after = start + whole;
            const auto next  = after == end ? loop.offset : after >= musicReader.getSampleCount() ? 0u : after;
            return {after, next};
        }

        bool onGetData(za::Vector<za::I16>& samples)
        {
            canReuseStart.storeRelaxed(false);
            if (!queue->consume(samples, last))
                return true; // An empty live block asks the mixer for silence without advancing the cursor

            return !samples.empty() && last.end == last.next;
        }

        void onSeek(const Time offset)
        {
            // play() requests position zero even for an untouched source.
            // Reuse data that the worker has already prepared for that seek.
            if (canReuseStart.exchangeAcqRel(false) && offset == Time{})
                return;

            queue->seek(timeToSamples(musicReader.getSampleRate(), musicReader.getChannelCount(), offset));
        }

        za::Optional<za::U64> onLoop()
        {
            if (source.isLooping())
                return za::makeOptional(last.next);

            if (last.end >= musicReader.getSampleCount())
                return za::nullOpt;

            // Loop points inside a non-looping source must not truncate playback.
            queue->seek(last.end);
            return za::makeOptional(last.end);
        }
    };

    SoundStreamState<MusicState> stream;

    explicit Impl(PlaybackDevice& playbackDevice, MusicReader& musicReader, const priv::MiniaudioSoundSource& source) :
        stream(playbackDevice,
               musicReader.getChannelMap(),
               musicReader.getSampleRate(),
               musicReader,
               source,
               musicReader.getSampleCount())
    {
    }

    ////////////////////////////////////////////////////////////
    // Lifetime tracking
    ////////////////////////////////////////////////////////////
    ZA_LIFETIME_DEPENDS_ON(MusicReader); // `Music` depends on `MusicReader`
};


////////////////////////////////////////////////////////////
Music::Music(PlaybackDevice& playbackDevice, MusicReader& musicReader, const AudioSettings& audioSettings) :
    m_impl(playbackDevice, musicReader, *this)
{
    ZA_LIFETIME_UPDATE_DEPENDENCY(&*m_impl, MusicReader, &m_impl->stream.state().original);
    applyAudioSettings(audioSettings);
}


////////////////////////////////////////////////////////////
Music::Music(PlaybackDevice& playbackDevice, MusicReader& musicReader) :
    Music{playbackDevice, musicReader, AudioSettings{}}
{
}


////////////////////////////////////////////////////////////
Music::~Music() = default;


////////////////////////////////////////////////////////////
void Music::setPlayingOffset(const Time playingOffset)
{
    m_impl->stream.setPlayingOffset(playingOffset);
}


////////////////////////////////////////////////////////////
priv::MiniaudioUtils::SoundBase& Music::getSoundBase() const
{
    return const_cast<Music*>(this)->m_impl->stream.getSoundBase();
}


////////////////////////////////////////////////////////////
Music::TimeSpan Music::getLoopPoints() const
{
    const auto& state = m_impl->stream.state();

    const auto sampleRate   = state.musicReader.getSampleRate();
    const auto channelCount = state.musicReader.getChannelCount();

    const LockGuard lock(state.loopMutex);

    return TimeSpan{samplesToTime(sampleRate, channelCount, state.loopSpan.offset),
                    samplesToTime(sampleRate, channelCount, state.loopSpan.length)};
}


////////////////////////////////////////////////////////////
void Music::setLoopPoints(const TimeSpan timePoints)
{
    auto& state = m_impl->stream.state();

    const auto sampleRate   = state.musicReader.getSampleRate();
    const auto channelCount = state.musicReader.getChannelCount();

    ZA_ASSERT(channelCount > 0u);
    ZA_ASSERT(sampleRate > 0u);

    const auto fileSampleCount = state.musicReader.getSampleCount();

    // The audio thread might be running, as `stop()` does not wait for it
    const auto setLoopSpan = [&state](const Span<za::U64> loopSpan)
    {
        const LockGuard lock(state.loopMutex);
        state.loopSpan = loopSpan;
        state.canReuseStart.storeRelease(false);
    };

    Span<za::U64> samplePoints{timeToSamples(sampleRate, channelCount, timePoints.offset),
                               timeToSamples(sampleRate, channelCount, timePoints.length)};

    if (fileSampleCount == 0u)
    {
        priv::errMsg("Music is not in a valid state to assign Loop Points.");
        return;
    }

    if (samplePoints.offset >= fileSampleCount)
    {
        priv::errMsg("LoopPoints offset val must be in range [0, Duration).");
        samplePoints = {0u, fileSampleCount};
    }
    else if (samplePoints.length == 0u)
    {
        priv::errMsg("LoopPoints length val must be nonzero.");
        samplePoints = {0u, fileSampleCount};
    }

    samplePoints.length = za::min(samplePoints.length, fileSampleCount - samplePoints.offset);

    if (samplePoints.offset == state.loopSpan.offset && samplePoints.length == state.loopSpan.length)
        return;

    const bool oldIsPlaying = isPlaying();
    const Time oldPos       = getPlayingOffset();

    stop();
    setLoopSpan(samplePoints);

    if (oldPos != Time{})
        setPlayingOffset(oldPos);

    if (oldIsPlaying)
        resume();
}


////////////////////////////////////////////////////////////
unsigned int Music::getUnderrunCount() const
{
    return m_impl->stream.state().queue->underruns();
}


////////////////////////////////////////////////////////////
const MusicReader& Music::getMusicReader() const
{
    return m_impl->stream.state().original;
}


////////////////////////////////////////////////////////////
PlaybackDevice& Music::getPlaybackDevice() const
{
    return m_impl->stream.getPlaybackDevice();
}

} // namespace za
