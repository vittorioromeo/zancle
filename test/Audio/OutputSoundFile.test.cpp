#include "AudioUtil.hpp"
#include "TemporaryFile.hpp"
#include "Tst/Tst.hpp"

#include "Zancle/Audio/OutputSoundFile.hpp"

#include "Zancle/Audio/ChannelMap.hpp"
#include "Zancle/Audio/InputSoundFile.hpp"
#include "Zancle/Audio/SoundChannel.hpp"

#include "Zancle/Fmt/FmtToString.hpp"

#include "Zancle/IO/Path.hpp"

#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/Memcmp.hpp"

#include "Zancle/Trait/IsCopyAssignable.hpp"
#include "Zancle/Trait/IsCopyConstructible.hpp"
#include "Zancle/Trait/IsDefaultConstructible.hpp"
#include "Zancle/Trait/IsNothrowMoveAssignable.hpp"
#include "Zancle/Trait/IsNothrowMoveConstructible.hpp"


TEST_CASE("[Audio] za::OutputSoundFile")
{
    SECTION("Type traits")
    {
        STATIC_CHECK(!ZA_IS_DEFAULT_CONSTRUCTIBLE(za::OutputSoundFile));
        STATIC_CHECK(!ZA_IS_COPY_CONSTRUCTIBLE(za::OutputSoundFile));
        STATIC_CHECK(!ZA_IS_COPY_ASSIGNABLE(za::OutputSoundFile));
        STATIC_CHECK(ZA_IS_NOTHROW_MOVE_CONSTRUCTIBLE(za::OutputSoundFile));
        STATIC_CHECK(ZA_IS_NOTHROW_MOVE_ASSIGNABLE(za::OutputSoundFile));
    }

    // Disambiguate temp-file names across parallel test processes
    const auto     pidSuffix = za::Path(za::fmtToString("-{}", za::testing::getProcessUniqueId()));
    const za::Path stems[]{U"tmp" + pidSuffix, U"tmp-ń" + pidSuffix, U"tmp-🐌" + pidSuffix};
    const za::Path extensions[]{U".wav", U".ogg", U".flac"};

    for (const auto& stem : stems)
    {
        for (const auto& extension : extensions)
        {
            const auto           filename = za::Path::getTempDirectory().value() / (stem + extension);
            const za::ChannelMap channelMap{za::SoundChannel::FrontLeft, za::SoundChannel::FrontRight};

            SECTION("openFromFile()")
            {
                {
                    auto outputSoundFile = za::OutputSoundFile::openFromFile(filename,
                                                                             44'100,
                                                                             static_cast<unsigned int>(channelMap.getSize()),
                                                                             channelMap);
                    CHECK(outputSoundFile.hasValue());
                    CHECK(za::Path(filename).exists());
                }

                CHECK(za::Path(filename).removeFromDisk());
            }
        }
    }

    SECTION("WAV with more than two channels")
    {
        const auto           filename = za::Path::getTempDirectory().value() / (stems[0] + extensions[0]);
        const za::ChannelMap channelMap{za::SoundChannel::FrontLeft,
                                        za::SoundChannel::FrontRight,
                                        za::SoundChannel::FrontCenter,
                                        za::SoundChannel::LowFrequencyEffects,
                                        za::SoundChannel::BackLeft,
                                        za::SoundChannel::BackRight};

        za::I16 samples[600];
        for (int i = 0; i < 600; ++i)
            samples[i] = static_cast<za::I16>((i - 300) * 100);

        {
            auto outputSoundFile = za::OutputSoundFile::openFromFile(filename, 44'100, 6, channelMap).value();
            outputSoundFile.write(samples, 600);
        }

        {
            auto inputSoundFile = za::InputSoundFile::openFromFile(filename);
            REQUIRE(inputSoundFile.hasValue());
            CHECK(inputSoundFile->getSampleCount() == 600);
            CHECK(inputSoundFile->getSampleRate() == 44'100);
            CHECK(inputSoundFile->getChannelCount() == 6);

            za::I16 readSamples[600]{};
            CHECK(inputSoundFile->read(readSamples, 600) == 600);
            CHECK(ZA_MEMCMP(readSamples, samples, sizeof(samples)) == 0);
        }

        CHECK(filename.removeFromDisk());
    }

    SECTION("Stereo with the right channel first")
    {
        const za::ChannelMap channelMap{za::SoundChannel::FrontRight, za::SoundChannel::FrontLeft};

        for (const auto& extension : {extensions[0], extensions[2]}) // Not OGG, which is lossy
        {
            const auto filename = za::Path::getTempDirectory().value() / (stems[0] + extension);

            {
                const za::I16 samples[]{1, -2, 3, -4};

                auto outputSoundFile = za::OutputSoundFile::openFromFile(filename, 44'100, 2, channelMap).value();
                outputSoundFile.write(samples, 4);
            }

            {
                auto inputSoundFile = za::InputSoundFile::openFromFile(filename).value();
                CHECK((inputSoundFile.getChannelMap()[0] == za::SoundChannel::FrontLeft));

                za::I16 readSamples[4]{};
                CHECK(inputSoundFile.read(readSamples, 4) == 4);
                CHECK(readSamples[0] == -2);
                CHECK(readSamples[1] == 1);
                CHECK(readSamples[2] == -4);
                CHECK(readSamples[3] == 3);
            }

            CHECK(filename.removeFromDisk());
        }
    }

    SECTION("FLAC with an incomplete last frame")
    {
        const auto           filename = za::Path::getTempDirectory().value() / (stems[0] + extensions[2]);
        const za::ChannelMap channelMap{za::SoundChannel::FrontLeft, za::SoundChannel::FrontRight};

        {
            const za::I16 samples[]{1, 2, 3, 4, 5};

            auto outputSoundFile = za::OutputSoundFile::openFromFile(filename, 44'100, 2, channelMap).value();
            outputSoundFile.write(samples, 5);
        }

        CHECK(za::InputSoundFile::openFromFile(filename).value().getSampleCount() == 4);
        CHECK(filename.removeFromDisk());
    }
}
