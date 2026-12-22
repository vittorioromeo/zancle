#include "Zancle/Audio/InputSoundFile.hpp"

// Other 1st party headers
#include "LoadIntoMemoryUtil.hpp"
#include "PiecewiseInputStream.hpp"
#include "StringifyArrayUtil.hpp" // IWYU pragma: keep
#include "SystemUtil.hpp"
#include "Tst/Tst.hpp"

#include "Zancle/Audio/ChannelMap.hpp"
#include "Zancle/Audio/SoundChannel.hpp"

#include "Zancle/IO/FileInputStream.hpp"
#include "Zancle/IO/InputStream.hpp"
#include "Zancle/IO/Path.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Container/Array.hpp"
#include "Zancle/Container/Vector.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Math/MinMax.hpp"

#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/Macros.hpp"
#include "Zancle/Base/SizeT.hpp"

#include "Zancle/Trait/IsCopyAssignable.hpp"
#include "Zancle/Trait/IsCopyConstructible.hpp"
#include "Zancle/Trait/IsDefaultConstructible.hpp"
#include "Zancle/Trait/IsNothrowMoveAssignable.hpp"
#include "Zancle/Trait/IsNothrowMoveConstructible.hpp"


namespace
{
////////////////////////////////////////////////////////////
struct FailingStream : za::InputStream
{
    explicit FailingStream(za::FileInputStream&& theFile) : file(ZA_MOVE(theFile))
    {
    }

    za::Optional<za::SizeT> read(void* data, za::SizeT size) override
    {
        if (broken)
            return brokenResult;

        return file.read(data, size);
    }

    za::Optional<za::SizeT> seek(za::SizeT position) override
    {
        return file.seek(position);
    }

    za::Optional<za::SizeT> tell() override
    {
        return file.tell();
    }

    za::Optional<za::SizeT> getSize() override
    {
        return file.getSize();
    }

    za::FileInputStream     file;
    bool                    broken{};
    za::Optional<za::SizeT> brokenResult; //!< No value for an error, 0 for a stream that ends too early
};

} // namespace


TEST_CASE("[Audio] za::InputSoundFile")
{
    SECTION("Type traits")
    {
        STATIC_CHECK(!ZA_IS_DEFAULT_CONSTRUCTIBLE(za::InputSoundFile));
        STATIC_CHECK(!ZA_IS_COPY_CONSTRUCTIBLE(za::InputSoundFile));
        STATIC_CHECK(!ZA_IS_COPY_ASSIGNABLE(za::InputSoundFile));
        STATIC_CHECK(ZA_IS_NOTHROW_MOVE_CONSTRUCTIBLE(za::InputSoundFile));
        STATIC_CHECK(ZA_IS_NOTHROW_MOVE_ASSIGNABLE(za::InputSoundFile));
    }

    SECTION("openFromFile()")
    {
        SECTION("Invalid file")
        {
            CHECK(!za::InputSoundFile::openFromFile("does/not/exist.wav").hasValue());
        }

        SECTION("Valid file")
        {
            const za::Path filenameSuffixes[] = {U"", U"-ń", U"-🐌"};
            for (const auto& filenameSuffix : filenameSuffixes)
            {

                SECTION("flac")
                {
                    const za::Path filename = U"ding" + filenameSuffix + U".flac";

                    const auto inputSoundFile = za::InputSoundFile::openFromFile(filename).value();
                    CHECK(inputSoundFile.getSampleCount() == 87'798);
                    CHECK(inputSoundFile.getChannelCount() == 1);
                    CHECK(inputSoundFile.getSampleRate() == 44'100);
                    CHECK(inputSoundFile.getDuration() == za::microseconds(1'990'884));
                    CHECK(inputSoundFile.getTimeOffset(/* sampleOffset */ 0u) == za::Time{});
                }

                SECTION("mp3")
                {
                    const za::Path filename = U"ding" + filenameSuffix + U".mp3";

                    const auto inputSoundFile = za::InputSoundFile::openFromFile(filename).value();
                    CHECK(inputSoundFile.getSampleCount() == 87'798);
                    CHECK(inputSoundFile.getChannelCount() == 1);
                    CHECK(inputSoundFile.getSampleRate() == 44'100);
                    CHECK(inputSoundFile.getDuration() == za::microseconds(1'990'884));
                    CHECK(inputSoundFile.getTimeOffset(/* sampleOffset */ 0u) == za::Time{});
                }

                SECTION("ogg")
                {
                    const za::Path filename = U"doodle_pop" + filenameSuffix + U".ogg";

                    const auto inputSoundFile = za::InputSoundFile::openFromFile(filename).value();
                    CHECK(inputSoundFile.getSampleCount() == 2'116'992);
                    CHECK(inputSoundFile.getChannelCount() == 2);
                    CHECK(inputSoundFile.getSampleRate() == 44'100);
                    CHECK(inputSoundFile.getDuration() == za::microseconds(24'002'176));
                    CHECK(inputSoundFile.getTimeOffset(/* sampleOffset */ 0u) == za::Time{});
                }

                SECTION("wav")
                {
                    const za::Path filename = U"killdeer" + filenameSuffix + U".wav";

                    const auto inputSoundFile = za::InputSoundFile::openFromFile(filename).value();
                    CHECK(inputSoundFile.getSampleCount() == 112'941);
                    CHECK(inputSoundFile.getChannelCount() == 1);
                    CHECK(inputSoundFile.getSampleRate() == 22'050);
                    CHECK(inputSoundFile.getDuration() == za::microseconds(5'122'040));
                    CHECK(inputSoundFile.getTimeOffset(/* sampleOffset */ 0u) == za::Time{});
                }
            }
        }
    }

    SECTION("openFromMemory()")
    {
        const auto memory         = loadIntoMemory("killdeer.wav");
        const auto inputSoundFile = za::InputSoundFile::openFromMemory(memory.data(), memory.size()).value();
        CHECK(inputSoundFile.getSampleCount() == 112'941);
        CHECK(inputSoundFile.getChannelCount() == 1);
        CHECK(inputSoundFile.getSampleRate() == 22'050);
        CHECK(inputSoundFile.getDuration() == za::microseconds(5'122'040));
        CHECK(inputSoundFile.getTimeOffset(/* sampleOffset */ 0u) == za::Time{});
    }

    SECTION("openFromMemory() with many channels")
    {
        // 16-bit PCM WAV file with a single frame, the channel counts are filled in below
        constexpr unsigned int maxChannelCount = 24u;
        za::U8 wav[44u + maxChannelCount * 2u]{'R', 'I', 'F', 'F', 0,  0, 0,   0,   'W', 'A',  'V',  'E', 'f', 'm', 't',
                                               ' ', 16,  0,   0,   0,  1, 0,   0,   0,   0x44, 0xAC, 0,   0,   0,   0,
                                               0,   0,   0,   0,   16, 0, 'd', 'a', 't', 'a',  0,    0,   0,   0};

        const auto open = [&wav](const unsigned int channelCount)
        {
            wav[4]  = static_cast<za::U8>(36u + channelCount * 2u); // RIFF chunk size
            wav[22] = static_cast<za::U8>(channelCount);
            wav[32] = static_cast<za::U8>(channelCount * 2u); // Bytes per frame
            wav[40] = static_cast<za::U8>(channelCount * 2u); // Data chunk size

            return za::InputSoundFile::openFromMemory(wav, 44u + channelCount * 2u);
        };

        const auto inputSoundFile = open(9u);
        REQUIRE(inputSoundFile.hasValue());
        CHECK(inputSoundFile->getChannelCount() == 9);
        CHECK((inputSoundFile->getChannelMap()[7] == za::SoundChannel::SideRight));
        CHECK((inputSoundFile->getChannelMap()[8] == za::SoundChannel::Unspecified));

        CHECK(open(20u).hasValue());
        CHECK(!open(21u).hasValue());
        CHECK(!open(maxChannelCount).hasValue());
    }

    SECTION("FLAC with unusual bit depths")
    {
        // Mono files with 16 equal samples
        constexpr za::U8 flac12Bit[]{0x66, 0x4C, 0x61, 0x43, 0x80, 0x00, 0x00, 0x22, 0x00, 0x10, 0x00, 0x10, 0x00, 0x00,
                                     0x00, 0x00, 0x00, 0x00, 0x0A, 0xC4, 0x40, 0xB0, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00,
                                     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                     0xFF, 0xF8, 0x60, 0x00, 0x00, 0x0F, 0xC7, 0x00, 0xD0, 0x00, 0x92, 0x12};
        constexpr za::U8 flac20Bit[]{0x66, 0x4C, 0x61, 0x43, 0x80, 0x00, 0x00, 0x22, 0x00, 0x10, 0x00, 0x10, 0x00, 0x00,
                                     0x00, 0x00, 0x00, 0x00, 0x0A, 0xC4, 0x41, 0x30, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00,
                                     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                     0xFF, 0xF8, 0x60, 0x00, 0x00, 0x0F, 0xC7, 0x00, 0x30, 0x00, 0x00, 0x1C, 0xEC};

        za::I16 samples[16]{};

        CHECK(za::InputSoundFile::openFromMemory(flac12Bit, sizeof(flac12Bit)).value().read(samples, 16) == 16);
        CHECK(samples[0] == -0x30'00);
        CHECK(samples[15] == -0x30'00);

        CHECK(za::InputSoundFile::openFromMemory(flac20Bit, sizeof(flac20Bit)).value().read(samples, 16) == 16);
        CHECK(samples[0] == 0x30'00);
        CHECK(samples[15] == 0x30'00);
    }

    SECTION("openFromStream()")
    {
        SECTION("flac")
        {
            auto       stream         = za::FileInputStream::open("ding.flac").value();
            const auto inputSoundFile = za::InputSoundFile::openFromStream(stream).value();
            CHECK(inputSoundFile.getSampleCount() == 87'798);
            CHECK(inputSoundFile.getChannelCount() == 1);
            CHECK(inputSoundFile.getSampleRate() == 44'100);
            CHECK(inputSoundFile.getDuration() == za::microseconds(1'990'884));
            CHECK(inputSoundFile.getTimeOffset(/* sampleOffset */ 0u) == za::Time{});
        }

        SECTION("mp3")
        {
            auto       stream         = za::FileInputStream::open("ding.mp3").value();
            const auto inputSoundFile = za::InputSoundFile::openFromStream(stream).value();
            CHECK(inputSoundFile.getSampleCount() == 87'798);
            CHECK(inputSoundFile.getChannelCount() == 1);
            CHECK(inputSoundFile.getSampleRate() == 44'100);
            CHECK(inputSoundFile.getDuration() == za::microseconds(1'990'884));
            CHECK(inputSoundFile.getTimeOffset(/* sampleOffset */ 0u) == za::Time{});
        }

        SECTION("ogg")
        {
            auto       stream         = za::FileInputStream::open("doodle_pop.ogg").value();
            const auto inputSoundFile = za::InputSoundFile::openFromStream(stream).value();
            CHECK(inputSoundFile.getSampleCount() == 2'116'992);
            CHECK(inputSoundFile.getChannelCount() == 2);
            CHECK(inputSoundFile.getSampleRate() == 44'100);
            CHECK(inputSoundFile.getDuration() == za::microseconds(24'002'176));
            CHECK(inputSoundFile.getTimeOffset(/* sampleOffset */ 0u) == za::Time{});
        }

        SECTION("wav")
        {
            auto       stream         = za::FileInputStream::open("killdeer.wav").value();
            const auto inputSoundFile = za::InputSoundFile::openFromStream(stream).value();
            CHECK(inputSoundFile.getSampleCount() == 112'941);
            CHECK(inputSoundFile.getChannelCount() == 1);
            CHECK(inputSoundFile.getSampleRate() == 22'050);
            CHECK(inputSoundFile.getDuration() == za::microseconds(5'122'040));
            CHECK(inputSoundFile.getTimeOffset(/* sampleOffset */ 0u) == za::Time{});
        }

        SECTION("Stream that returns its data in pieces")
        {
            for (const char* const name : {"ding.flac", "ding.mp3", "doodle_pop.ogg", "killdeer.wav"})
            {
                za::testing::PiecewiseInputStream stream(name);

                auto actual = za::InputSoundFile::openFromStream(stream);
                REQUIRE(actual.hasValue());

                auto expected = za::InputSoundFile::openFromFile(name).value();
                CHECK(actual->getSampleCount() == expected.getSampleCount());

                za::Array<za::I16, 30'000> actualSamples{};
                za::Array<za::I16, 30'000> expectedSamples{};
                CHECK(actual->read(actualSamples.data(), actualSamples.size()) == actualSamples.size());
                CHECK(expected.read(expectedSamples.data(), expectedSamples.size()) == expectedSamples.size());
                CHECK((actualSamples == expectedSamples));
            }
        }

        SECTION("Stream that fails in the middle")
        {
            struct FailingInputStream : za::FileInputStream
            {
                explicit FailingInputStream(const char* const name) :
                    za::FileInputStream(za::FileInputStream::open(name).value())
                {
                }

                [[nodiscard]] za::Optional<za::SizeT> read(void* data, za::SizeT size) override
                {
                    constexpr za::SizeT failurePosition = 10'000u;

                    const za::SizeT position = tell().value();
                    if (position >= failurePosition)
                        return za::nullOpt;

                    return za::FileInputStream::read(data, za::min(size, failurePosition - position));
                }
            };

            for (const char* const name : {"ding.flac", "ding.mp3", "killdeer.wav"})
            {
                FailingInputStream stream(name);

                auto inputSoundFile = za::InputSoundFile::openFromStream(stream);
                REQUIRE(inputSoundFile.hasValue());

                za::Array<za::I16, 87'000> samples{};
                const za::U64              readCount = inputSoundFile->read(samples.data(), samples.size());
                CHECK(readCount > 0u);
                CHECK(readCount < samples.size());
                CHECK(inputSoundFile->read(samples.data(), samples.size()) == 0u);
            }
        }
    }

    SECTION("seek(za::U64)")
    {
        SECTION("flac")
        {
            auto       inputSoundFile = za::InputSoundFile::openFromFile("ding.flac").value();
            const auto sampleOffset   = inputSoundFile.seek(1000);
            CHECK(inputSoundFile.getTimeOffset(sampleOffset) == za::microseconds(22'675));
            CHECK(sampleOffset == 1000);
        }

        SECTION("mp3")
        {
            auto       inputSoundFile = za::InputSoundFile::openFromFile("ding.mp3").value();
            const auto sampleOffset   = inputSoundFile.seek(1000);
            CHECK(inputSoundFile.getTimeOffset(sampleOffset) == za::microseconds(22'675));
            CHECK(sampleOffset == 1000);
        }

        SECTION("ogg")
        {
            auto       inputSoundFile = za::InputSoundFile::openFromFile("doodle_pop.ogg").value();
            const auto sampleOffset   = inputSoundFile.seek(1000);
            CHECK(inputSoundFile.getTimeOffset(sampleOffset) == za::microseconds(11'337));
            CHECK(sampleOffset == 1000);
        }

        SECTION("wav")
        {
            auto       inputSoundFile = za::InputSoundFile::openFromFile("killdeer.wav").value();
            const auto sampleOffset   = inputSoundFile.seek(1000);
            CHECK(inputSoundFile.getTimeOffset(sampleOffset) == za::microseconds(45'351));
            CHECK(sampleOffset == 1000);
        }
    }

    SECTION("Cut off FLAC file")
    {
        const auto memory         = loadIntoMemory("ding.flac");
        auto       inputSoundFile = za::InputSoundFile::openFromMemory(memory.data(), memory.size() / 2).value();

        za::Array<za::I16, 4> samples{};

        // There is no data at this position
        CHECK(inputSoundFile.seek(80'000) == 80'000);
        CHECK(inputSoundFile.read(samples.data(), samples.size()) == 0);

        CHECK(inputSoundFile.seek(0) == 0);
        CHECK(inputSoundFile.read(samples.data(), samples.size()) == 4);
        CHECK(samples == za::Array<za::I16, 4>{0, 1, -1, 4});
    }

    SECTION("OGG file with a gap after the header")
    {
        const auto memory = loadIntoMemory("doodle_pop.ogg");

        // Leave out the first pages with samples, as in a radio stream that was recorded from the middle
        za::Vector<char> recording;

        for (za::SizeT page = 0, offset = 0; offset < memory.size(); ++page)
        {
            // The last of the 27 bytes of a page header is the number of segments, their sizes follow
            const auto* const header       = reinterpret_cast<const za::U8*>(memory.data() + offset);
            const za::SizeT   segmentCount = header[26];

            za::SizeT pageSize = 27 + segmentCount;
            for (za::SizeT i = 0; i < segmentCount; ++i)
                pageSize += header[27 + i];

            if (page < 2 || page >= 10)
                recording.emplaceBackRange(memory.data() + offset, pageSize);

            offset += pageSize;
        }

        auto inputSoundFile = za::InputSoundFile::openFromMemory(recording.data(), recording.size()).value();
        CHECK(inputSoundFile.getSampleCount() == 1'479'680);

        za::I16 samples[1000];
        za::U64 sampleCount = 0;
        while (const za::U64 count = inputSoundFile.read(samples, 1000))
            sampleCount += count;

        CHECK(sampleCount == 1'479'680);
    }

    SECTION("Stream with read errors")
    {
        za::Array<za::I16, 4> samples{};

        for (const char* filename : {"ding.flac", "ding.mp3", "doodle_pop.ogg", "killdeer.wav"})
            for (const bool endsEarly : {false, true})
            {
                FailingStream stream(za::FileInputStream::open(filename).value());
                auto          inputSoundFile = za::InputSoundFile::openFromStream(stream).value();

                // The first reads may still return samples that were decoded earlier
                stream.broken = true;
                if (endsEarly)
                    stream.brokenResult.emplace(za::SizeT{0});
                else
                    (void)inputSoundFile.seek(40'000);

                for (int i = 0; i < 30'000 && inputSoundFile.read(samples.data(), samples.size()) != 0; ++i)
                    ;

                CHECK(inputSoundFile.read(samples.data(), samples.size()) == 0);
                CHECK(inputSoundFile.read(samples.data(), samples.size()) == 0);

                stream.broken = false;
                (void)inputSoundFile.seek(40'000);
                CHECK(inputSoundFile.read(samples.data(), samples.size()) == 4);
            }
    }

    SECTION("seek(Time)")
    {
        auto       inputSoundFile = za::InputSoundFile::openFromFile("ding.flac").value();
        const auto sampleOffset   = inputSoundFile.seek(za::milliseconds(100));
        CHECK(inputSoundFile.getSampleCount() == 87'798);
        CHECK(inputSoundFile.getChannelCount() == 1);
        CHECK(inputSoundFile.getSampleRate() == 44'100);
        CHECK(inputSoundFile.getDuration() == za::microseconds(1'990'884));
        CHECK(inputSoundFile.getTimeOffset(sampleOffset) == za::milliseconds(100));
        CHECK(sampleOffset == 4410);

        // The time offset of a sample leads back to that sample
        bool allEqual = true;
        for (za::U64 i = 0; i < inputSoundFile.getSampleCount(); i += 997)
            allEqual = allEqual && inputSoundFile.seek(inputSoundFile.getTimeOffset(i)) == i;
        CHECK(allEqual);

        CHECK(inputSoundFile.seek(za::milliseconds(-100)) == 0);
        CHECK(inputSoundFile.seek(za::microseconds(9'223'372'036'854'775'807)) == inputSoundFile.getSampleCount());
    }

    SECTION("read()")
    {
        auto inputSoundFile = za::InputSoundFile::openFromFile("ding.flac").value();

        SECTION("Null address")
        {
            CHECK(inputSoundFile.read(nullptr, 10) == 0);
        }

        za::Array<za::I16, 4> samples{};

        SECTION("Zero count")
        {
            CHECK(inputSoundFile.read(samples.data(), 0) == 0);
        }

        SECTION("Successful read")
        {
            SECTION("flac")
            {
                inputSoundFile = za::InputSoundFile::openFromFile("ding.flac").value();
                CHECK(inputSoundFile.read(samples.data(), samples.size()) == 4);
                CHECK(samples == za::Array<za::I16, 4>{0, 1, -1, 4});
                CHECK(inputSoundFile.read(samples.data(), samples.size()) == 4);
                CHECK(samples == za::Array<za::I16, 4>{1, 4, 9, 6});
            }

            SECTION("mp3")
            {
                inputSoundFile = za::InputSoundFile::openFromFile("ding.mp3").value();
                CHECK(inputSoundFile.read(samples.data(), samples.size()) == 4);
                CHECK(samples == za::Array<za::I16, 4>{0, -2, 0, 2});
                CHECK(inputSoundFile.read(samples.data(), samples.size()) == 4);
                CHECK(samples == za::Array<za::I16, 4>{1, 4, 6, 8});
            }

            SECTION("ogg")
            {
                inputSoundFile = za::InputSoundFile::openFromFile("doodle_pop.ogg").value();
                CHECK(inputSoundFile.read(samples.data(), samples.size()) == 4);
                CHECK(samples == za::Array<za::I16, 4>{-827, -985, -1168, -1319});
                CHECK(inputSoundFile.read(samples.data(), samples.size()) == 4);
                CHECK(samples == za::Array<za::I16, 4>{-1738, -1883, -2358, -2497});
            }

            SECTION("wav")
            {
                // Cannot be tested since reading from a .wav file triggers UB
            }
        }
    }
}
