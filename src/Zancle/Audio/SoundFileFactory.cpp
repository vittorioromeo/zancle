// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Audio/SoundFileFactory.hpp"

#include "Zancle/Audio/SoundFileReaderFlac.hpp"
#include "Zancle/Audio/SoundFileReaderMp3.hpp"
#include "Zancle/Audio/SoundFileReaderOgg.hpp"
#include "Zancle/Audio/SoundFileReaderWav.hpp"
#include "Zancle/Audio/SoundFileWriterFlac.hpp"
#include "Zancle/Audio/SoundFileWriterOgg.hpp"
#include "Zancle/Audio/SoundFileWriterWav.hpp"

#include "Zancle/IO/FileInputStream.hpp"
#include "Zancle/IO/MemoryInputStream.hpp"
#include "Zancle/IO/Path.hpp"
#include "Zancle/IO/PathUtils.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Algorithm/Find.hpp"

#include "Zancle/Vocabulary/UniquePtr.hpp"

#include "Zancle/Base/SizeT.hpp"


namespace
{
////////////////////////////////////////////////////////////
template <typename T>
using CreateFnPtr = za::UniquePtr<T> (*)();

using ReaderCheckFnPtr = bool (*)(za::InputStream&);
using WriterCheckFnPtr = bool (*)(const za::Path&);


////////////////////////////////////////////////////////////
template <typename T, typename TCheckFnPtr>
struct FactoryEntry
{
    CreateFnPtr<T> create; //!< Identifies the reader or writer type
    TCheckFnPtr    check;  //!< Tells whether it can handle a given stream or filename
};

using ReaderEntry = FactoryEntry<za::SoundFileReader, ReaderCheckFnPtr>;
using WriterEntry = FactoryEntry<za::SoundFileWriter, WriterCheckFnPtr>;


////////////////////////////////////////////////////////////
[[nodiscard]] za::Vector<ReaderEntry>& getReaderEntries()
{
    // Pre-populated with the default readers on construction
    static za::Vector<ReaderEntry>
        result{ReaderEntry{&za::priv::createReader<za::priv::SoundFileReaderFlac>, &za::priv::SoundFileReaderFlac::check},
               ReaderEntry{&za::priv::createReader<za::priv::SoundFileReaderMp3>, &za::priv::SoundFileReaderMp3::check},
               ReaderEntry{&za::priv::createReader<za::priv::SoundFileReaderOgg>, &za::priv::SoundFileReaderOgg::check},
               ReaderEntry{&za::priv::createReader<za::priv::SoundFileReaderWav>, &za::priv::SoundFileReaderWav::check}};

    return result;
}


////////////////////////////////////////////////////////////
[[nodiscard]] za::Vector<WriterEntry>& getWriterEntries()
{
    // Pre-populated with the default writers on construction
    static za::Vector<WriterEntry>
        result{WriterEntry{&za::priv::createWriter<za::priv::SoundFileWriterFlac>, &za::priv::SoundFileWriterFlac::check},
               WriterEntry{&za::priv::createWriter<za::priv::SoundFileWriterOgg>, &za::priv::SoundFileWriterOgg::check},
               WriterEntry{&za::priv::createWriter<za::priv::SoundFileWriterWav>, &za::priv::SoundFileWriterWav::check}};

    return result;
}


////////////////////////////////////////////////////////////
template <typename TEntry>
[[nodiscard]] TEntry* findEntry(za::Vector<TEntry>& entries, const auto create)
{
    return za::findIf(entries.begin(), entries.end(), [&](const TEntry& entry) { return entry.create == create; });
}


////////////////////////////////////////////////////////////
template <typename TEntry>
void addEntry(za::Vector<TEntry>& entries, const TEntry& entry)
{
    if (findEntry(entries, entry.create) == entries.end())
        entries.pushBack(entry);
}


////////////////////////////////////////////////////////////
template <typename TEntry>
void removeEntry(za::Vector<TEntry>& entries, const auto create)
{
    if (TEntry* const entry = findEntry(entries, create); entry != entries.end())
        entries.erase(entry);
}

} // namespace


namespace za
{
////////////////////////////////////////////////////////////
za::UniquePtr<SoundFileReader> SoundFileFactory::createReaderFromFilename(const Path& filename)
{
    za::UniquePtr<SoundFileReader> result; // Use a single local variable for NRVO

    auto stream = FileInputStream::open(filename);
    if (!stream.hasValue())
    {
        priv::errMsg("Failed to open sound file (couldn't open stream)\n{}", priv::PathDebugFormatter{filename});
        return result; // Null
    }

    result = createReaderFromStream(*stream);
    if (result == nullptr)
        priv::errMsg("Sound file: {}", priv::PathDebugFormatter{filename});

    return result;
}


////////////////////////////////////////////////////////////
za::UniquePtr<SoundFileReader> SoundFileFactory::createReaderFromMemory(const void* data, za::SizeT sizeInBytes)
{
    MemoryInputStream stream(data, sizeInBytes);
    return createReaderFromStream(stream);
}


////////////////////////////////////////////////////////////
za::UniquePtr<SoundFileReader> SoundFileFactory::createReaderFromStream(InputStream& stream)
{
    // Test the stream for all the registered factories
    for (const auto& [fpCreate, fpCheck] : getReaderEntries())
    {
        if (!stream.seek(0).hasValue())
        {
            priv::errMsg("Failed to seek sound stream");
            return nullptr;
        }

        if (fpCheck(stream))
            return fpCreate();
    }

    // No suitable reader found
    priv::errMsg("Failed to open sound file from stream (format not supported)");
    return nullptr;
}


////////////////////////////////////////////////////////////
za::UniquePtr<SoundFileWriter> SoundFileFactory::createWriterFromFilename(const Path& filename)
{
    // Test the filename in all the registered factories
    for (const auto& [fpCreate, fpCheck] : getWriterEntries())
    {
        if (fpCheck(filename))
            return fpCreate();
    }

    // No suitable writer found
    priv::errMsg("Failed to open sound file (format not supported)\n{}", priv::PathDebugFormatter{filename});
    return nullptr;
}


////////////////////////////////////////////////////////////
void SoundFileFactory::registerReaderImpl(CreateFnPtr<SoundFileReader> key, ReaderCheckFnPtr value)
{
    addEntry(getReaderEntries(), {key, value});
}


////////////////////////////////////////////////////////////
void SoundFileFactory::unregisterReaderImpl(CreateFnPtr<SoundFileReader> key)
{
    removeEntry(getReaderEntries(), key);
}


////////////////////////////////////////////////////////////
bool SoundFileFactory::isReaderRegisteredImpl(CreateFnPtr<SoundFileReader> key)
{
    return findEntry(getReaderEntries(), key) != getReaderEntries().end();
}


////////////////////////////////////////////////////////////
void SoundFileFactory::registerWriterImpl(CreateFnPtr<SoundFileWriter> key, WriterCheckFnPtr value)
{
    addEntry(getWriterEntries(), {key, value});
}


////////////////////////////////////////////////////////////
void SoundFileFactory::unregisterWriterImpl(CreateFnPtr<SoundFileWriter> key)
{
    removeEntry(getWriterEntries(), key);
}


////////////////////////////////////////////////////////////
bool SoundFileFactory::isWriterRegisteredImpl(CreateFnPtr<SoundFileWriter> key)
{
    return findEntry(getWriterEntries(), key) != getWriterEntries().end();
}

} // namespace za
