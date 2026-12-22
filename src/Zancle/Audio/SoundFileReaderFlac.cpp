// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Audio/SoundFileReaderFlac.hpp"

#include "Zancle/Audio/SoundChannel.hpp"
#include "Zancle/Audio/SoundFileReader.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/IO/InputStream.hpp"

#include "Zancle/Algorithm/Copy.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Vocabulary/Optional.hpp"
#include "Zancle/Vocabulary/UniquePtr.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/SizeT.hpp"

#include <FLAC/format.h>
#include <FLAC/ordinals.h>
#include <FLAC/stream_decoder.h>


namespace
{
////////////////////////////////////////////////////////////
/// \brief Hold the state that is passed to the decoder callbacks
///
////////////////////////////////////////////////////////////
struct FlacClientData
{
    za::InputStream*          stream{};
    za::SoundFileReader::Info info;
    za::I16*                  buffer{};
    za::U64                   remaining{};
    za::Vector<za::I16>       leftovers;
    bool                      error{};
};


////////////////////////////////////////////////////////////
FLAC__StreamDecoderReadStatus streamRead(const FLAC__StreamDecoder*, FLAC__byte buffer[], za::SizeT* bytes, void* clientData)
{
    auto* data = static_cast<FlacClientData*>(clientData);

    if (const za::Optional count = data->stream->read(buffer, *bytes))
    {
        // The decoder only accepts the end of the stream together with a count of 0, it would go on reading otherwise
        *bytes = *count;
        return *count > 0 ? FLAC__STREAM_DECODER_READ_STATUS_CONTINUE : FLAC__STREAM_DECODER_READ_STATUS_END_OF_STREAM;
    }

    return FLAC__STREAM_DECODER_READ_STATUS_ABORT;
}


////////////////////////////////////////////////////////////
FLAC__StreamDecoderSeekStatus streamSeek(const FLAC__StreamDecoder*, FLAC__uint64 absoluteByteOffset, void* clientData)
{
    auto* data = static_cast<FlacClientData*>(clientData);

    if (data->stream->seek(static_cast<za::SizeT>(absoluteByteOffset)).hasValue())
        return FLAC__STREAM_DECODER_SEEK_STATUS_OK;

    return FLAC__STREAM_DECODER_SEEK_STATUS_ERROR;
}


////////////////////////////////////////////////////////////
FLAC__StreamDecoderTellStatus streamTell(const FLAC__StreamDecoder*, FLAC__uint64* absoluteByteOffset, void* clientData)
{
    auto* data = static_cast<FlacClientData*>(clientData);

    if (const za::Optional position = data->stream->tell())
    {
        *absoluteByteOffset = *position;
        return FLAC__STREAM_DECODER_TELL_STATUS_OK;
    }

    return FLAC__STREAM_DECODER_TELL_STATUS_ERROR;
}


////////////////////////////////////////////////////////////
FLAC__StreamDecoderLengthStatus streamLength(const FLAC__StreamDecoder*, FLAC__uint64* streamLength, void* clientData)
{
    auto* data = static_cast<FlacClientData*>(clientData);

    if (const za::Optional count = data->stream->getSize())
    {
        *streamLength = *count;
        return FLAC__STREAM_DECODER_LENGTH_STATUS_OK;
    }

    return FLAC__STREAM_DECODER_LENGTH_STATUS_ERROR;
}


////////////////////////////////////////////////////////////
FLAC__bool streamEof(const FLAC__StreamDecoder*, void* clientData)
{
    auto* data = static_cast<FlacClientData*>(clientData);

    return data->stream->tell() == data->stream->getSize();
}


////////////////////////////////////////////////////////////
FLAC__StreamDecoderWriteStatus streamWrite(const FLAC__StreamDecoder*,
                                           const FLAC__Frame*       frame,
                                           const FLAC__int32* const buffer[],
                                           void*                    clientData)
{
    auto* data = static_cast<FlacClientData*>(clientData);

    const unsigned int channelCount = frame->header.channels;
    const za::SizeT    sampleCount  = za::SizeT{frame->header.blocksize} * channelCount;

    // Decode straight to the output buffer if the whole block fits. If not, or when seeking (0 remaining), decode to
    // the leftovers. This callback can run more than once per decoded frame, so they might not be empty.
    const bool fits = data->remaining >= sampleCount;
    if (!fits)
        data->leftovers.reserveMore(sampleCount);

    za::I16* out = fits ? data->buffer : data->leftovers.end();

    // Samples have 4 to 32 bits, we keep the 16 most significant ones
    const int shift = static_cast<int>(frame->header.bits_per_sample) - 16;

    for (unsigned int i = 0; i < frame->header.blocksize; ++i)
        for (unsigned int j = 0; j < channelCount; ++j)
            *out++ = static_cast<za::I16>(shift >= 0 ? buffer[j][i] >> shift : buffer[j][i] << -shift);

    if (fits)
    {
        data->buffer = out;
        data->remaining -= sampleCount;
    }
    else
    {
        data->leftovers.unsafeSetSize(data->leftovers.size() + sampleCount);

        // Move the first leftovers to the room that is left in the output buffer
        const auto* const firstKept = data->leftovers.begin() + data->remaining;
        za::copy(data->leftovers.cbegin(), firstKept, data->buffer);
        data->leftovers.erase(data->leftovers.cbegin(), firstKept);
        data->remaining = 0;
    }

    return FLAC__STREAM_DECODER_WRITE_STATUS_CONTINUE;
}


////////////////////////////////////////////////////////////
void streamMetadata(const FLAC__StreamDecoder*, const FLAC__StreamMetadata* meta, void* clientData)
{
    auto* data = static_cast<FlacClientData*>(clientData);

    if (meta->type == FLAC__METADATA_TYPE_STREAMINFO)
    {
        data->info.sampleCount = meta->data.stream_info.total_samples * meta->data.stream_info.channels;
        data->info.sampleRate  = meta->data.stream_info.sample_rate;

        using enum za::SoundChannel;

        // For FLAC channel mapping refer to: https://xiph.org/flac/format.html#frame_header
        switch (meta->data.stream_info.channels)
        {
            case 0:
                za::priv::errMsg("No channels in FLAC file");
                break;
            case 1:
                data->info.channelMap = {Mono};
                break;
            case 2:
                data->info.channelMap = {FrontLeft, FrontRight};
                break;
            case 3:
                data->info.channelMap = {FrontLeft, FrontRight, FrontCenter};
                break;
            case 4:
                data->info.channelMap = {FrontLeft, FrontRight, BackLeft, BackRight};
                break;
            case 5:
                data->info.channelMap = {FrontLeft, FrontRight, FrontCenter, BackLeft, BackRight};
                break;
            case 6:
                data->info.channelMap = {FrontLeft, FrontRight, FrontCenter, LowFrequencyEffects, BackLeft, BackRight};
                break;
            case 7:
                data->info.channelMap = {FrontLeft, FrontRight, FrontCenter, LowFrequencyEffects, BackCenter, SideLeft, SideRight};
                break;
            case 8:
                data->info.channelMap =
                    {FrontLeft, FrontRight, FrontCenter, LowFrequencyEffects, BackLeft, BackRight, SideLeft, SideRight};
                break;
            default:
                za::priv::errMsg("FLAC files with more than 8 channels not supported");
                ZA_ASSERT(false);
                break;
        }
    }
}


////////////////////////////////////////////////////////////
void streamError(const FLAC__StreamDecoder*, FLAC__StreamDecoderErrorStatus, void* clientData)
{
    auto* data  = static_cast<FlacClientData*>(clientData);
    data->error = true;
}

} // namespace


namespace za::priv
{
////////////////////////////////////////////////////////////
struct SoundFileReaderFlac::Impl
{
    struct FlacStreamDecoderDeleter
    {
        void operator()(FLAC__StreamDecoder* theDecoder) const
        {
            if (theDecoder == nullptr)
                return;

            FLAC__stream_decoder_finish(theDecoder);
            FLAC__stream_decoder_delete(theDecoder);
        }
    };

    za::UniquePtr<FLAC__StreamDecoder, FlacStreamDecoderDeleter> decoder; //!< FLAC decoder
    FlacClientData clientData;                                            //!< Structure passed to the decoder callbacks
};


////////////////////////////////////////////////////////////
SoundFileReaderFlac::SoundFileReaderFlac() = default;


////////////////////////////////////////////////////////////
SoundFileReaderFlac::~SoundFileReaderFlac() = default;


////////////////////////////////////////////////////////////
bool SoundFileReaderFlac::check(InputStream& stream)
{
    // Create a decoder
    FLAC__StreamDecoder* decoder = FLAC__stream_decoder_new();
    if (!decoder)
        return false;

    // Stop at the first error, the decoder would go on to search for FLAC data, up to the end of the file
    const auto readUntilError =
        [](const FLAC__StreamDecoder* theDecoder, FLAC__byte buffer[], za::SizeT* bytes, void* clientData)
    {
        if (static_cast<const FlacClientData*>(clientData)->error)
            return FLAC__STREAM_DECODER_READ_STATUS_ABORT;

        return streamRead(theDecoder, buffer, bytes, clientData);
    };

    // Initialize the decoder with our callbacks
    FlacClientData data;
    data.stream = &stream;
    data.error  = false;
    FLAC__stream_decoder_init_stream(decoder,
                                     readUntilError,
                                     &streamSeek,
                                     &streamTell,
                                     &streamLength,
                                     &streamEof,
                                     &streamWrite,
                                     nullptr,
                                     &streamError,
                                     &data);

    // Read the header
    const bool valid = FLAC__stream_decoder_process_until_end_of_metadata(decoder) != 0;

    // Destroy the decoder
    FLAC__stream_decoder_finish(decoder);
    FLAC__stream_decoder_delete(decoder);

    return valid && !data.error;
}


////////////////////////////////////////////////////////////
za::Optional<SoundFileReader::Info> SoundFileReaderFlac::open(InputStream& stream)
{
    // Create the decoder
    m_impl->decoder.reset(FLAC__stream_decoder_new());
    if (!m_impl->decoder)
    {
        priv::errMsg("Failed to open FLAC file (failed to allocate the decoder)");
        return za::nullOpt;
    }

    // Initialize the decoder with our callbacks
    m_impl->clientData.stream = &stream;
    FLAC__stream_decoder_init_stream(m_impl->decoder.get(),
                                     &streamRead,
                                     &streamSeek,
                                     &streamTell,
                                     &streamLength,
                                     &streamEof,
                                     &streamWrite,
                                     &streamMetadata,
                                     &streamError,
                                     &m_impl->clientData);

    // Read the header
    if (!FLAC__stream_decoder_process_until_end_of_metadata(m_impl->decoder.get()))
    {
        m_impl->decoder.reset();
        priv::errMsg("Failed to open FLAC file (failed to read metadata)");
        return za::nullOpt;
    }

    // Retrieve the sound properties
    return za::makeOptional(m_impl->clientData.info); // was filled in the "metadata" callback
}


////////////////////////////////////////////////////////////
void SoundFileReaderFlac::seek(za::U64 sampleOffset)
{
    ZA_ASSERT(m_impl->decoder != nullptr &&
              "No decoder available. Call SoundFileReaderFlac::open() to create a new one.");

    // Reset the callback data (the "write" callback will be called)
    m_impl->clientData.buffer    = nullptr;
    m_impl->clientData.remaining = 0;
    m_impl->clientData.leftovers.clear();

    // After a failed seek or a read error of the stream, the decoder refuses to seek and to read until it is flushed.
    // Not flushed right after the failure, as `read` would then return samples from an unknown position.
    if (const auto state = FLAC__stream_decoder_get_state(m_impl->decoder.get());
        state == FLAC__STREAM_DECODER_SEEK_ERROR || state == FLAC__STREAM_DECODER_ABORTED)
        FLAC__stream_decoder_flush(m_impl->decoder.get());

    // FLAC decoder expects absolute sample offset, so we take the channel count out
    if (sampleOffset < m_impl->clientData.info.sampleCount)
    {
        // The "write" callback will populate the leftovers buffer with the first batch of samples from the
        // seek destination, and since we want that data in this typical case, we don't re-clear it afterward
        FLAC__stream_decoder_seek_absolute(m_impl->decoder.get(),
                                           sampleOffset / m_impl->clientData.info.channelMap.getSize());
    }
    else
    {
        // FLAC decoder can't skip straight to EOF, so we short-seek by one sample and skip the rest
        FLAC__stream_decoder_seek_absolute(m_impl->decoder.get(),
                                           (m_impl->clientData.info.sampleCount /
                                            m_impl->clientData.info.channelMap.getSize()) -
                                               1);
        FLAC__stream_decoder_skip_single_frame(m_impl->decoder.get());

        // This was re-populated during the seek, but we're skipping everything in this, so we need it emptied
        m_impl->clientData.leftovers.clear();
    }
}


////////////////////////////////////////////////////////////
za::U64 SoundFileReaderFlac::read(za::I16* samples, za::U64 maxCount)
{
    ZA_ASSERT(m_impl->decoder != nullptr &&
              "No decoder available. Call SoundFileReaderFlac::open() to create a new one.");

    // If there are leftovers from previous call, use it first
    const za::SizeT left = m_impl->clientData.leftovers.size();
    if (left > 0)
    {
        if (left > maxCount)
        {
            // There are more leftovers than needed
            auto& leftovers = m_impl->clientData.leftovers;

            za::copy(leftovers.begin(), leftovers.begin() + maxCount, samples);
            leftovers.erase(leftovers.begin(), leftovers.begin() + maxCount);

            return maxCount;
        }

        // We can use all the leftovers and decode new frames
        za::copy(m_impl->clientData.leftovers.begin(), m_impl->clientData.leftovers.end(), samples);
    }

    // Reset the data that will be used in the callback
    m_impl->clientData.buffer    = samples + left;
    m_impl->clientData.remaining = maxCount - left;
    m_impl->clientData.leftovers.clear();

    // Decode frames one by one until we reach the requested sample count, the end of file or an error
    while (m_impl->clientData.remaining > 0)
    {
        // Everything happens in the "write" callback
        // This will break on any fatal error (does not include EOF)
        if (!FLAC__stream_decoder_process_single(m_impl->decoder.get()))
            break;

        // Break on EOF, and on a read error of the stream, which is not reported as a fatal error
        if (const auto state = FLAC__stream_decoder_get_state(m_impl->decoder.get());
            state == FLAC__STREAM_DECODER_END_OF_STREAM || state == FLAC__STREAM_DECODER_ABORTED)
            break;
    }

    return maxCount - m_impl->clientData.remaining;
}

} // namespace za::priv
