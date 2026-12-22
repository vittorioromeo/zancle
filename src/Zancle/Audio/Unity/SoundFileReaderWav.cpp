// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Audio/SoundFileReaderWav.hpp"

#include "Zancle/Audio/ChannelMap.hpp"
#include "Zancle/Audio/Priv/MiniaudioUtils.hpp"
#include "Zancle/Audio/SoundChannel.hpp"
#include "Zancle/Audio/SoundFileReader.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/IO/InputStream.hpp"
#include "Zancle/IO/InputStreamUtils.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/GetArraySize.hpp"
#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/Macros.hpp"
#include "Zancle/Base/SizeT.hpp"

#include <miniaudio.h>


namespace
{
ma_result onRead(ma_decoder* decoder, void* buffer, za::SizeT bytesToRead, za::SizeT* bytesRead)
{
    auto*              stream = static_cast<za::InputStream*>(decoder->pUserData);
    const za::Optional count  = za::priv::readFully(*stream, buffer, bytesToRead);

    *bytesRead = count.valueOr(0u); // miniaudio uses it even if an error is returned
    return count.hasValue() ? MA_SUCCESS : MA_ERROR;
}

ma_result onSeek(ma_decoder* decoder, ma_int64 byteOffset, ma_seek_origin origin)
{
    auto* stream = static_cast<za::InputStream*>(decoder->pUserData);

    switch (origin)
    {
        case ma_seek_origin_start:
        {
            if (!stream->seek(static_cast<za::SizeT>(byteOffset)).hasValue())
                return MA_ERROR;

            return MA_SUCCESS;
        }
        case ma_seek_origin_current:
        {
            if (!stream->tell().hasValue())
                return MA_ERROR;

            if (!stream->seek(stream->tell().value() + static_cast<za::SizeT>(byteOffset)).hasValue())
                return MA_ERROR;

            return MA_SUCCESS;
        }
        // According to miniaudio comments, ma_seek_origin_end is not used by decoders
        default:
            return MA_ERROR;
    }
}
} // namespace


namespace za::priv
{
////////////////////////////////////////////////////////////
struct SoundFileReaderWav::Impl
{
    za::Optional<ma_decoder> decoder;        //!< wav decoder
    ma_uint32                channelCount{}; //!< Number of channels
};


////////////////////////////////////////////////////////////
bool SoundFileReaderWav::check(InputStream& stream)
{
    auto config           = ma_decoder_config_init_default();
    config.encodingFormat = ma_encoding_format_wav;
    config.format         = ma_format_s16;
    ma_decoder decoder{};

    if (ma_decoder_init(&onRead, &onSeek, &stream, &config, &decoder) == MA_SUCCESS)
    {
        ma_decoder_uninit(&decoder);
        return true;
    }

    return false;
}


////////////////////////////////////////////////////////////
SoundFileReaderWav::SoundFileReaderWav() = default;


////////////////////////////////////////////////////////////
SoundFileReaderWav::~SoundFileReaderWav()
{
    if (m_impl->decoder.hasValue())
    {
        if (const ma_result result = ma_decoder_uninit(m_impl->decoder.asPtr()); result != MA_SUCCESS)
            priv::MiniaudioUtils::fail("uninitialize wav decoder", result);
    }
}


////////////////////////////////////////////////////////////
za::Optional<SoundFileReader::Info> SoundFileReaderWav::open(InputStream& stream)
{
    if (m_impl->decoder.hasValue())
    {
        if (const ma_result result = ma_decoder_uninit(m_impl->decoder.asPtr()); result != MA_SUCCESS)
        {
            priv::MiniaudioUtils::fail("uninitialize wav decoder", result);
            return za::nullOpt;
        }
    }
    else
    {
        m_impl->decoder.emplace();
    }

    auto config           = ma_decoder_config_init_default();
    config.encodingFormat = ma_encoding_format_wav;
    config.format         = ma_format_s16;

    if (const ma_result result = ma_decoder_init(&onRead, &onSeek, &stream, &config, m_impl->decoder.asPtr());
        result != MA_SUCCESS)
    {
        priv::MiniaudioUtils::fail("initialize wav decoder", result);
        m_impl->decoder = za::nullOpt;
        return za::nullOpt;
    }

    ma_uint64 frameCount{};
    if (const ma_result result = ma_decoder_get_available_frames(m_impl->decoder.asPtr(), &frameCount); result != MA_SUCCESS)
    {
        priv::MiniaudioUtils::fail("get available frames from wav decoder", result);
        return za::nullOpt;
    }

    auto       format = ma_format_unknown;
    ma_uint32  sampleRate{};
    ma_channel channelMap[SoundChannelCount]{};

    if (const ma_result result = ma_decoder_get_data_format(m_impl->decoder.asPtr(),
                                                            &format,
                                                            &m_impl->channelCount,
                                                            &sampleRate,
                                                            channelMap,
                                                            za::getArraySize(channelMap));
        result != MA_SUCCESS)
    {
        priv::MiniaudioUtils::fail("get data format from wav decoder", result);
        return za::nullOpt;
    }

    // The channel count comes from the file
    if (m_impl->channelCount > SoundChannelCount)
    {
        priv::errMsg("WAV files with more than {} channels not supported", static_cast<unsigned int>(SoundChannelCount));
        return za::nullOpt;
    }

    ChannelMap soundChannels;

    for (auto i = 0u; i < m_impl->channelCount; ++i)
        soundChannels.append(priv::MiniaudioUtils::miniaudioChannelToSoundChannel(za::U8{channelMap[i]}));

    return za::makeOptional<Info>({frameCount * m_impl->channelCount, sampleRate, ZA_MOVE(soundChannels)});
}


////////////////////////////////////////////////////////////
void SoundFileReaderWav::seek(za::U64 sampleOffset)
{
    ZA_ASSERT(m_impl->decoder.hasValue() &&
              "wav decoder not initialized. Call SoundFileReaderWav::open() to initialize it.");

    if (const ma_result result = ma_decoder_seek_to_pcm_frame(m_impl->decoder.asPtr(), sampleOffset / m_impl->channelCount);
        result != MA_SUCCESS)
        priv::MiniaudioUtils::fail("seek wav sound stream", result);
}


////////////////////////////////////////////////////////////
za::U64 SoundFileReaderWav::read(za::I16* samples, za::U64 maxCount)
{
    ZA_ASSERT(m_impl->decoder.hasValue() &&
              "wav decoder not initialized. Call SoundFileReaderWav::open() to initialize it.");

    ma_uint64 framesRead{};

    if (const ma_result result = ma_decoder_read_pcm_frames(m_impl->decoder.asPtr(),
                                                            samples,
                                                            maxCount / m_impl->channelCount,
                                                            &framesRead);
        result != MA_SUCCESS && result != MA_AT_END)
        priv::MiniaudioUtils::fail("read from wav sound stream", result);

    return framesRead * m_impl->channelCount;
}

} // namespace za::priv
