// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Audio/MusicReader.hpp"

#include "Zancle/Audio/InputSoundFile.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/Concurrency/AtomicMutex.hpp"
#include "Zancle/Concurrency/LockGuard.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Vocabulary/Optional.hpp"
#include "Zancle/Vocabulary/PassKey.hpp"

#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/Macros.hpp"
#include "Zancle/Base/SizeT.hpp"

#include <memory>


namespace za
{
////////////////////////////////////////////////////////////
struct MusicReader::Impl
{
    struct Decoder
    {
        InputSoundFile        file;
        za::Optional<za::U64> position;
        AtomicMutex           mutex;
        explicit Decoder(InputSoundFile&& source) : file(ZA_MOVE(source))
        {
        }
    };

    std::shared_ptr<Decoder> decoder;
    explicit Impl(InputSoundFile&& source) : decoder(std::make_shared<Decoder>(ZA_MOVE(source)))
    {
    }
};


////////////////////////////////////////////////////////////
MusicReader::MusicReader(const MusicReader& other, za::PassKey<Music>&&) : m_impl(*other.m_impl)
{
}


////////////////////////////////////////////////////////////
MusicReader::MusicReader(za::PassKey<MusicReader>&&, InputSoundFile&& file) :
    m_impl(ZA_MOVE(file))
{
}


////////////////////////////////////////////////////////////
MusicReader::~MusicReader()                                 = default;
MusicReader::MusicReader(MusicReader&&) noexcept            = default;
MusicReader& MusicReader::operator=(MusicReader&&) noexcept = default;


////////////////////////////////////////////////////////////
za::Optional<MusicReader> MusicReader::tryOpenFromInputSoundFile(za::Optional<InputSoundFile>&& optFile,
                                                                 const char* const              errorContext)
{
    if (!optFile.hasValue())
    {
        priv::errMsg("Failed to open music from {}", errorContext);
        return za::nullOpt;
    }

    // Such a file can still be opened, but it cannot be played: its samples have no duration
    if (optFile->getChannelCount() == 0u || optFile->getSampleRate() == 0u)
    {
        priv::errMsg("Failed to open music from {} (codec returned invalid metadata)", errorContext);
        return za::nullOpt;
    }

    return za::makeOptional<MusicReader>(za::PassKey<MusicReader>{}, ZA_MOVE(*optFile));
}


////////////////////////////////////////////////////////////
za::Optional<MusicReader> MusicReader::openFromFile(const Path& filename)
{
    return tryOpenFromInputSoundFile(InputSoundFile::openFromFile(filename), "file");
}


////////////////////////////////////////////////////////////
za::Optional<MusicReader> MusicReader::openFromMemory(const void* const data, const za::SizeT sizeInBytes)
{
    return tryOpenFromInputSoundFile(InputSoundFile::openFromMemory(data, sizeInBytes), "memory");
}


////////////////////////////////////////////////////////////
za::Optional<MusicReader> MusicReader::openFromStream(InputStream& stream)
{
    return tryOpenFromInputSoundFile(InputSoundFile::openFromStream(stream), "stream");
}


////////////////////////////////////////////////////////////
Time MusicReader::getDuration() const
{
    return m_impl->decoder->file.getDuration();
}


////////////////////////////////////////////////////////////
unsigned int MusicReader::getChannelCount() const
{
    return m_impl->decoder->file.getChannelCount();
}


////////////////////////////////////////////////////////////
unsigned int MusicReader::getSampleRate() const
{
    return m_impl->decoder->file.getSampleRate();
}


////////////////////////////////////////////////////////////
const ChannelMap& MusicReader::getChannelMap() const
{
    return m_impl->decoder->file.getChannelMap();
}


////////////////////////////////////////////////////////////
[[nodiscard]] za::U64 MusicReader::getSampleCount() const
{
    return m_impl->decoder->file.getSampleCount();
}


////////////////////////////////////////////////////////////
MusicReader::SeekAndReadResult MusicReader::seekAndRead(const za::U64 sampleOffset, za::I16* const samples, const za::U64 maxCount)
{
    const LockGuard lock(m_impl->decoder->mutex);

    auto& file     = m_impl->decoder->file;
    auto& position = m_impl->decoder->position;

    // Seeking is slow in compressed files, so continue from the end of the last read when possible
    const bool contiguous          = position.hasValue() && *position == sampleOffset;
    const auto clampedSampleOffset = contiguous ? sampleOffset : file.seek(sampleOffset);
    const auto readSamples         = file.read(samples, maxCount);

    // Only trust full reads that end on a whole frame inside the file, `seek` treats every other offset differently
    const za::U64 end = clampedSampleOffset + readSamples;

    if (readSamples == maxCount && end % file.getChannelCount() == 0u && end <= file.getSampleCount())
        position.emplace(end);
    else
        position.reset();

    return SeekAndReadResult{clampedSampleOffset, readSamples};
}

} // namespace za
