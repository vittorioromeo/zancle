#include "Zancle/Audio/Sound.hpp"

#include "Zancle/Audio/AudioContext.hpp"
#include "Zancle/Audio/PlaybackDevice.hpp"

// Other 1st party headers
#include "AudioUtil.hpp"
#include "SystemUtil.hpp"
#include "Tst/Tst.hpp"

#include "Zancle/Audio/ChannelMap.hpp"
#include "Zancle/Audio/EffectProcessor.hpp"
#include "Zancle/Audio/SoundBuffer.hpp"
#include "Zancle/Audio/SoundChannel.hpp"

#include "Zancle/IO/Path.hpp"

#include "Zancle/Lifetime/LifetimeDependee.hpp"

#include "Zancle/Concurrency/Atomic.hpp"
#include "Zancle/Concurrency/Thread.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Chrono/Clock.hpp"
#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Vocabulary/Optional.hpp"
#include "Zancle/Vocabulary/UniquePtr.hpp"

#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/Macros.hpp"

#include "Zancle/Trait/HasVirtualDestructor.hpp"
#include "Zancle/Trait/IsConstructible.hpp"
#include "Zancle/Trait/IsCopyAssignable.hpp"
#include "Zancle/Trait/IsCopyConstructible.hpp"
#include "Zancle/Trait/IsMoveAssignable.hpp"
#include "Zancle/Trait/IsMoveConstructible.hpp"
#include "Zancle/Trait/IsNothrowMoveAssignable.hpp"
#include "Zancle/Trait/IsNothrowMoveConstructible.hpp"

TEST_CASE("[Audio] za::Sound" * tst::skip(skipAudioDeviceTests))
{
    auto               audioContext = za::AudioContext::create().value();
    za::PlaybackDevice playbackDevice{za::AudioContext::getDefaultPlaybackDeviceHandle().value()};

    SECTION("Type traits")
    {
        STATIC_CHECK(!ZA_IS_CONSTRUCTIBLE(za::Sound, za::SoundBuffer&&));
        STATIC_CHECK(!ZA_IS_CONSTRUCTIBLE(za::Sound, const za::SoundBuffer&&));
        STATIC_CHECK(!ZA_IS_COPY_CONSTRUCTIBLE(za::Sound));
        STATIC_CHECK(!ZA_IS_COPY_ASSIGNABLE(za::Sound));
        STATIC_CHECK(!ZA_IS_MOVE_CONSTRUCTIBLE(za::Sound));
        STATIC_CHECK(!ZA_IS_NOTHROW_MOVE_CONSTRUCTIBLE(za::Sound));
        STATIC_CHECK(!ZA_IS_MOVE_ASSIGNABLE(za::Sound));
        STATIC_CHECK(!ZA_IS_NOTHROW_MOVE_ASSIGNABLE(za::Sound));
        STATIC_CHECK(ZA_HAS_VIRTUAL_DESTRUCTOR(za::Sound));
    }

    const auto soundBuffer = za::SoundBuffer::loadFromFile("ding.flac").value();

    SECTION("Replacing the caller's buffer does not invalidate playing samples")
    {
        auto      buffer = za::SoundBuffer::loadFromFile("ding.flac").value();
        za::Sound sound(playbackDevice, buffer);
        sound.setLooping(true);
        REQUIRE(sound.play());
        const za::I16 mono[] = {0};
        buffer = za::SoundBuffer::loadFromSamples(mono, 1, za::ChannelMap{za::SoundChannel::Mono}, 8000).value();
        for (int i = 1; i < 200; ++i)
        {
            sound.setPlayingOffset(za::milliseconds(i));
            CHECK(sound.getPlayingOffset() >= za::Time{});
        }
        CHECK(sound.stop());
        CHECK(sound.getPlayingOffset() == za::Time{});
    }

    SECTION("Construction")
    {
        const za::Sound sound(playbackDevice, soundBuffer);
        CHECK(&sound.getBuffer() == &soundBuffer);
        CHECK(!sound.isLooping());
        CHECK(sound.getPlayingOffset() == za::Time{});
        CHECK(!sound.isPlaying());
    }

    SECTION("Get buffer")
    {
        za::Sound sound(playbackDevice, soundBuffer);
        CHECK(&sound.getBuffer() == &soundBuffer);
    }

    SECTION("Set/get loop")
    {
        za::Sound sound(playbackDevice, soundBuffer);
        sound.setLooping(true);
        CHECK(sound.isLooping());
    }

    SECTION("Set/get playing offset")
    {
        za::Sound sound(playbackDevice, soundBuffer);
        sound.setPlayingOffset(za::seconds(10));
        CHECK(sound.getPlayingOffset() == za::seconds(10));
    }

    SECTION("Sound buffer move")
    {
        auto soundBufferA = za::SoundBuffer::loadFromFile("ding.flac").value();
        auto soundBufferB = za::SoundBuffer::loadFromFile("ding.flac").value();

        const za::Sound sound(playbackDevice, soundBufferA);
        CHECK(&sound.getBuffer() == &soundBufferA);
        CHECK(!sound.isLooping());
        CHECK(sound.getPlayingOffset() == za::Time{});
        CHECK(!sound.isPlaying());

        soundBufferB = ZA_MOVE(soundBufferA);
        CHECK(&sound.getBuffer() == &soundBufferA);
    }

    SECTION("Multiple sounds and buffers -- copy")
    {
        auto soundBufferA = za::SoundBuffer::loadFromFile("ding.flac").value();
        auto soundBufferB = za::SoundBuffer::loadFromFile("ding.flac").value();

        const za::Sound soundA(playbackDevice, soundBufferA);
        const za::Sound soundB(playbackDevice, soundBufferB);

        CHECK(&soundA.getBuffer() == &soundBufferA);
        CHECK(&soundB.getBuffer() == &soundBufferB);

        soundBufferB = soundBufferA;

        CHECK(&soundA.getBuffer() == &soundBufferA);
        CHECK(&soundB.getBuffer() == &soundBufferB);
    }

    SECTION("Multiple sounds and buffers")
    {
        auto soundBufferA = za::SoundBuffer::loadFromFile("ding.flac").value();
        auto soundBufferB = za::SoundBuffer::loadFromFile("ding.flac").value();

        const za::Sound soundA(playbackDevice, soundBufferA);
        const za::Sound soundB(playbackDevice, soundBufferB);

        CHECK(&soundA.getBuffer() == &soundBufferA);
        CHECK(&soundB.getBuffer() == &soundBufferB);

        soundBufferB = ZA_MOVE(soundBufferA);

        CHECK(&soundA.getBuffer() == &soundBufferA);
        CHECK(&soundB.getBuffer() == &soundBufferB);
    }

    SECTION("Sounds are played to the end")
    {
        for (const unsigned int frameCount : {30u, 1000u, 5003u})
        {
            const za::Vector<za::I16> samples(frameCount, za::I16{10'000});

            const auto buffer = za::SoundBuffer::loadFromSamples(samples.data(),
                                                                 samples.size(),
                                                                 za::ChannelMap{za::SoundChannel::Mono},
                                                                 playbackDevice.getSampleRate())
                                    .value();

            za::Atomic<unsigned int> playedFrameCount{0u};

            za::Sound sound(playbackDevice, buffer);
            sound.setSpatializationEnabled(false);

            // Counts the frames of the sound, and makes no noise
            CHECK(sound.setEffectProcessor(
                [&playedFrameCount, increment = za::makeUnique<unsigned int>(1u)](const float*  inputFrames,
                                    unsigned int& inputFrameCount,
                                    float*        outputFrames,
                                    unsigned int& outputFrameCount,
                                    unsigned int  frameChannelCount)
            {
                for (unsigned int i = 0u; inputFrames != nullptr && i < inputFrameCount; ++i)
                    if (inputFrames[i * frameChannelCount] != 0.f)
                        playedFrameCount.fetchAddSeqCst(*increment);

                for (unsigned int i = 0u; i < outputFrameCount * frameChannelCount; ++i)
                    outputFrames[i] = 0.f;
            }));

            for (unsigned int playCount = 1u; playCount <= 2u; ++playCount)
            {
                CHECK(sound.play());

                const za::Clock clock;
                while (sound.isPlaying() && clock.getElapsedTime() < za::seconds(5))
                    za::ThisThread::sleepFor(za::milliseconds(1));

                CHECK(!sound.isPlaying());

                // The resampler of miniaudio always holds one frame back
                CHECK(playedFrameCount.loadSeqCst() + 1u == playCount * frameCount);
            }
        }
    }

#if defined(ZA_ENABLE_LIFETIME_TRACKING)
    SECTION("Lifetime tracking")
    {
        SECTION("Return local from function")
        {
            const auto badFunction = [&playbackDevice]
            {
                const auto localSoundBuffer = za::SoundBuffer::loadFromFile("ding.flac").value();
                return za::Sound(playbackDevice, localSoundBuffer);
            };

            const za::priv::LifetimeDependee::TestingModeGuard guard{"SoundBuffer"};
            CHECK(!guard.fatalErrorTriggered("SoundBuffer"));

            badFunction();

            CHECK(guard.fatalErrorTriggered("SoundBuffer"));
        }

        SECTION("Move struct holding both dependee and dependant")
        {
            struct BadStruct
            {
                explicit BadStruct(za::PlaybackDevice& thePlaybackDevice) :
                    memberSoundBuffer{za::SoundBuffer::loadFromFile("ding.flac").value()},
                    memberSound{thePlaybackDevice, memberSoundBuffer}
                {
                }

                za::SoundBuffer memberSoundBuffer;
                za::Sound       memberSound;
            };

            const za::priv::LifetimeDependee::TestingModeGuard guard{"SoundBuffer"};
            CHECK(!guard.fatalErrorTriggered("SoundBuffer"));

            za::Optional<BadStruct> badStruct0;
            badStruct0.emplace(playbackDevice);
            CHECK(!guard.fatalErrorTriggered("SoundBuffer"));

            badStruct0.reset();
            CHECK(!guard.fatalErrorTriggered("SoundBuffer"));
        }

        SECTION("Dependee move assignment")
        {
            const za::priv::LifetimeDependee::TestingModeGuard guard{"SoundBuffer"};
            CHECK(!guard.fatalErrorTriggered("SoundBuffer"));

            auto sb0 = za::SoundBuffer::loadFromFile("ding.flac").value();
            CHECK(!guard.fatalErrorTriggered("SoundBuffer"));

            za::Sound s0(playbackDevice, sb0);
            CHECK(!guard.fatalErrorTriggered("SoundBuffer"));

            sb0 = za::SoundBuffer::loadFromFile("ding.flac").value();
            CHECK(!guard.fatalErrorTriggered("SoundBuffer"));
        }

        SECTION("Dependee destroyed before dependant")
        {
            const za::priv::LifetimeDependee::TestingModeGuard guard{"SoundBuffer"};
            CHECK(!guard.fatalErrorTriggered("SoundBuffer"));

            auto optDependee = za::SoundBuffer::loadFromFile("ding.flac");
            CHECK(optDependee.hasValue());
            CHECK(!guard.fatalErrorTriggered("SoundBuffer"));

            za::Sound s0(playbackDevice, *optDependee);
            CHECK(!guard.fatalErrorTriggered("SoundBuffer"));

            optDependee.reset();
            CHECK(guard.fatalErrorTriggered("SoundBuffer"));
        }
    }
#endif
}
