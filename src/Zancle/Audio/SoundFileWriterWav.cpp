// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Audio/SoundFileWriterWav.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/IO/IO.hpp"
#include "Zancle/IO/Path.hpp"
#include "Zancle/IO/PathUtils.hpp"

#include "Zancle/Algorithm/AdjacentFind.hpp"
#include "Zancle/Algorithm/Find.hpp"
#include "Zancle/Algorithm/Sort.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/Memcpy.hpp"
#include "Zancle/Base/PtrDiffT.hpp"
#include "Zancle/Base/SizeT.hpp"


namespace
{
////////////////////////////////////////////////////////////
/// \brief Bytes of a WAV header, integers are appended in little endian
///
////////////////////////////////////////////////////////////
struct WavHeader
{
    char      bytes[68]; //!< Room for the largest header we write (`WAVE_FORMAT_EXTENSIBLE`)
    za::SizeT size{0u};

    void addTag(const char (&tag)[5])
    {
        ZA_MEMCPY(bytes + size, tag, 4u);
        size += 4u;
    }

    void addU16(const za::U32 value)
    {
        bytes[size++] = static_cast<char>(value & 0xFFu);
        bytes[size++] = static_cast<char>((value >> 8u) & 0xFFu);
    }

    void addU32(const za::U32 value)
    {
        addU16(value & 0xFF'FFu);
        addU16(value >> 16u);
    }
};


////////////////////////////////////////////////////////////
[[nodiscard]] bool patchU32(za::OutFile& file, const za::PtrDiffT position, const za::U32 value)
{
    WavHeader patch;
    patch.addU32(value);
    return file.seekPos(position) && file.write(patch.bytes, patch.size);
}

} // namespace


namespace za::priv
{
////////////////////////////////////////////////////////////
struct SoundFileWriterWav::Impl
{
    za::Optional<za::OutFile> file;             //!< Output file handle (empty before `open()`)
    unsigned int              channelCount{};   //!< Channel count of the sound being written
    za::PtrDiffT              headerSize{};     //!< Size of the header, whose last field is the size of the samples
    za::SizeT                 remapTable[18]{}; //!< Table we use to remap source to target channel order
};


////////////////////////////////////////////////////////////
bool SoundFileWriterWav::check(const Path& filename)
{
    return filename.extensionIs(".wav");
}


////////////////////////////////////////////////////////////
SoundFileWriterWav::SoundFileWriterWav() = default;


////////////////////////////////////////////////////////////
SoundFileWriterWav::~SoundFileWriterWav()
{
    if (!m_impl->file.hasValue())
        return;

    // Best-effort header finalization. Per-step failures get logged but
    // don't abort the cleanup -- the destructor of `m_impl->file` then
    // closes the OS handle. Destructors can't propagate errors.
    const auto reportFailure = [](const char* op) { priv::errMsg("WAV writer cleanup: {} failed", op); };

    auto& file = *m_impl->file;

    if (!file.flush())
        reportFailure("flush");

    za::PtrDiffT fileSizeRaw = 0;
    if (!file.tellPos(fileSizeRaw))
        reportFailure("tellPos");

    const auto fileSize = static_cast<za::U32>(fileSizeRaw);

    if (!patchU32(file, 4, fileSize - 8u)) // 8 bytes RIFF header
        reportFailure("RIFF chunk-size patch");

    if (!patchU32(file, m_impl->headerSize - 4, fileSize - static_cast<za::U32>(m_impl->headerSize)))
        reportFailure("data chunk-size patch");
}


////////////////////////////////////////////////////////////
bool SoundFileWriterWav::open(const Path& filename, unsigned int sampleRate, unsigned int channelCount, const ChannelMap& channelMap)
{
    auto channelMask = 0u;

    if (channelCount == 0)
    {
        priv::errMsg("WAV sound file channel count 0");
        return false;
    }

    if (channelCount == 1)
    {
        m_impl->remapTable[0] = 0;
    }
    else if (channelCount == 2)
    {
        // The header of a stereo file does not say which channel is which, readers expect the left one first
        const bool swapped = channelMap[0] == SoundChannel::FrontRight && channelMap[1] == SoundChannel::FrontLeft;

        m_impl->remapTable[0] = swapped ? 1 : 0;
        m_impl->remapTable[1] = swapped ? 0 : 1;
    }
    else
    {
        // For WAVE channel mapping refer to:
        // https://learn.microsoft.com/en-us/previous-versions/windows/hardware/design/dn653308(v=vs.85)#default-channel-ordering
        enum : unsigned int
        {
            speakerFrontLeft          = 0x1u,
            speakerFrontRight         = 0x2u,
            speakerFrontCenter        = 0x4u,
            speakerLowFrequency       = 0x8u,
            speakerBackLeft           = 0x10u,
            speakerBackRight          = 0x20u,
            speakerFrontLeftOfCenter  = 0x40u,
            speakerFrontRightOfCenter = 0x80u,
            speakerBackCenter         = 0x1'00u,
            speakerSideLeft           = 0x2'00u,
            speakerSideRight          = 0x4'00u,
            speakerTopCenter          = 0x8'00u,
            speakerTopFrontLeft       = 0x10'00u,
            speakerTopFrontCenter     = 0x20'00u,
            speakerTopFrontRight      = 0x40'00u,
            speakerTopBackLeft        = 0x80'00u,
            speakerTopBackCenter      = 0x1'00'00u,
            speakerTopBackRight       = 0x2'00'00u
        };

        struct SupportedChannel
        {
            za::U32      bit;
            SoundChannel channel;
        };

        za::Vector<SupportedChannel>
            targetChannelMap{{speakerFrontLeft, SoundChannel::FrontLeft},
                             SupportedChannel{speakerFrontRight, SoundChannel::FrontRight},
                             SupportedChannel{speakerFrontCenter, SoundChannel::FrontCenter},
                             SupportedChannel{speakerLowFrequency, SoundChannel::LowFrequencyEffects},
                             SupportedChannel{speakerBackLeft, SoundChannel::BackLeft},
                             SupportedChannel{speakerBackRight, SoundChannel::BackRight},
                             SupportedChannel{speakerFrontLeftOfCenter, SoundChannel::FrontLeftOfCenter},
                             SupportedChannel{speakerFrontRightOfCenter, SoundChannel::FrontRightOfCenter},
                             SupportedChannel{speakerBackCenter, SoundChannel::BackCenter},
                             SupportedChannel{speakerSideLeft, SoundChannel::SideLeft},
                             SupportedChannel{speakerSideRight, SoundChannel::SideRight},
                             SupportedChannel{speakerTopCenter, SoundChannel::TopCenter},
                             SupportedChannel{speakerTopFrontLeft, SoundChannel::TopFrontLeft},
                             SupportedChannel{speakerTopFrontCenter, SoundChannel::TopFrontCenter},
                             SupportedChannel{speakerTopFrontRight, SoundChannel::TopFrontRight},
                             SupportedChannel{speakerTopBackLeft, SoundChannel::TopBackLeft},
                             SupportedChannel{speakerTopBackCenter, SoundChannel::TopBackCenter},
                             SupportedChannel{speakerTopBackRight, SoundChannel::TopBackRight}};


        // Check for duplicate channel entries
        {
            auto sortedChannelMap = channelMap;
            za::quickSort(sortedChannelMap.begin(), sortedChannelMap.end());

            if (za::adjacentFind(sortedChannelMap.begin(), sortedChannelMap.end()) != sortedChannelMap.end())
            {
                priv::errMsg("Duplicate channels in channel map");
                return false;
            }
        }

        // Construct the target channel map by removing unused channels
        for (auto* iter = targetChannelMap.begin(); iter != targetChannelMap.end();)
        {
            if (za::find(channelMap.begin(), channelMap.end(), iter->channel) == channelMap.end())
                iter = targetChannelMap.erase(iter);
            else
                ++iter;
        }

        // Verify that all the input channels exist in the target channel map
        for (const SoundChannel channel : channelMap)
        {
            if (za::findIf(targetChannelMap.begin(), targetChannelMap.end(), [channel](const SupportedChannel& c) {
                return c.channel == channel;
            }) == targetChannelMap.end())
            {
                priv::errMsg("Could not map all input channels to a channel supported by WAV");
                return false;
            }
        }

        // Build the remap table
        for (auto i = 0u; i < channelCount; ++i)
            m_impl->remapTable[i] = static_cast<za::SizeT>(
                za::find(channelMap.begin(), channelMap.end(), targetChannelMap[i].channel) - channelMap.begin());

        // Generate the channel mask
        for (const auto& channel : targetChannelMap)
            channelMask |= channel.bit;
    }

    // Save the channel count
    m_impl->channelCount = channelCount;

    // Open the file
    m_impl->file = za::OutFile::open(filename.c_str(), FileOpenMode::bin);
    if (!m_impl->file.hasValue())
    {
        priv::errMsg("Failed to open WAV sound file for writing\n{}", priv::PathDebugFormatter{filename});
        return false;
    }

    // Write the header
    return writeHeader(sampleRate, channelCount, channelMask);
}


////////////////////////////////////////////////////////////
void SoundFileWriterWav::write(const za::I16* samples, za::U64 count)
{
    ZA_ASSERT(count % m_impl->channelCount == 0);
    ZA_ASSERT(m_impl->file.hasValue() && "WAV writer: `write` called before `open`");

    if (count % m_impl->channelCount != 0)
        priv::errMsg("Writing samples to WAV sound file requires writing full frames at a time");

    const unsigned int channelCount = m_impl->channelCount;

    // Samples are remapped and converted to little endian here, then written many at a time
    char chunk[4096];
    static_assert(sizeof(chunk) >= sizeof(m_impl->remapTable), "Must be able to hold a frame");

    while (count >= channelCount)
    {
        za::SizeT chunkSize = 0u;

        while (count >= channelCount && chunkSize + channelCount * sizeof(za::I16) <= sizeof(chunk))
        {
            for (auto i = 0u; i < channelCount; ++i)
            {
                const auto sample = static_cast<za::U16>(samples[m_impl->remapTable[i]]);

                chunk[chunkSize++] = static_cast<char>(sample & 0xFFu);
                chunk[chunkSize++] = static_cast<char>(sample >> 8u);
            }

            samples += channelCount;
            count -= channelCount;
        }

        // The base class's `write` is `void`; we can't propagate errors upward.
        // Log via `errMsg` so the user notices a truncated/corrupt output file.
        if (!m_impl->file->write(chunk, chunkSize))
        {
            priv::errMsg("WAV writer: write failed; output truncated");
            return;
        }
    }
}


////////////////////////////////////////////////////////////
bool SoundFileWriterWav::writeHeader(unsigned int sampleRate, unsigned int channelCount, unsigned int channelMask)
{
    ZA_ASSERT(m_impl->file.hasValue() && "WAV writer: `writeHeader` called before `open`");

    const bool extensible = channelCount > 2u;

    WavHeader header;

    header.addTag("RIFF");
    header.addU32(0u); // RIFF chunk size, patched in the destructor
    header.addTag("WAVE");

    header.addTag("fmt ");
    header.addU32(extensible ? 40u : 16u);         // Chunk size
    header.addU16(extensible ? 65'534u : 1u);      // `WAVE_FORMAT_EXTENSIBLE` or `WAVE_FORMAT_PCM`
    header.addU16(channelCount);                   // Channel count
    header.addU32(sampleRate);                     // Sample rate
    header.addU32(sampleRate * channelCount * 2u); // Bytes per second
    header.addU16(channelCount * 2u);              // Bytes per frame
    header.addU16(16u);                            // Bits per sample

    if (extensible)
    {
        header.addU16(22u); // Size of the fields below
        header.addU16(16u); // Valid bits per sample
        header.addU32(channelMask);

        // PCM subformat: 00000001-0000-0010-8000-00AA00389B71
        header.addU32(0x00'00'00'01u);
        header.addU32(0x00'10'00'00u);
        header.addU32(0xAA'00'00'80u);
        header.addU32(0x71'9B'38'00u);
    }

    header.addTag("data");
    header.addU32(0u); // Data chunk size, patched in the destructor

    m_impl->headerSize = static_cast<za::PtrDiffT>(header.size);

    if (!m_impl->file->write(header.bytes, header.size))
    {
        priv::errMsg("WAV writer: header write failed");
        return false;
    }

    return true;
}

} // namespace za::priv
