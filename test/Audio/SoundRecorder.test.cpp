#include "Zancle/Audio/SoundRecorder.hpp"

#include "Zancle/Audio/AudioContext.hpp"
#include "Zancle/Audio/CaptureDevice.hpp"

// Other 1st party headers
#include "AudioUtil.hpp"
#include "Tst/Tst.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/SizeT.hpp"

#include "Zancle/Trait/IsConstructible.hpp"
#include "Zancle/Trait/IsCopyAssignable.hpp"
#include "Zancle/Trait/IsCopyConstructible.hpp"
#include "Zancle/Trait/IsNothrowMoveAssignable.hpp"
#include "Zancle/Trait/IsNothrowMoveConstructible.hpp"


static_assert(!ZA_IS_CONSTRUCTIBLE(za::SoundRecorder));
static_assert(!ZA_IS_COPY_CONSTRUCTIBLE(za::SoundRecorder));
static_assert(!ZA_IS_COPY_ASSIGNABLE(za::SoundRecorder));
static_assert(!ZA_IS_NOTHROW_MOVE_CONSTRUCTIBLE(za::SoundRecorder));
static_assert(!ZA_IS_NOTHROW_MOVE_ASSIGNABLE(za::SoundRecorder));


namespace
{
////////////////////////////////////////////////////////////
struct CountingRecorder : za::SoundRecorder
{
    ~CountingRecorder() override
    {
        (void)stop();
    }

    bool onStart(za::CaptureDevice&) override
    {
        ++startCount;
        return true;
    }

    bool onProcessSamples(const za::I16*, za::SizeT) override
    {
        return true;
    }

    bool onStop(za::CaptureDevice&) override
    {
        ++stopCount;
        return true;
    }

    int startCount{};
    int stopCount{};
};

} // namespace


TEST_CASE("[Audio] za::SoundRecorder" * tst::skip(skipAudioDeviceTests))
{
    auto       audioContext = za::AudioContext::create().value();
    const auto handle       = za::AudioContext::getDefaultCaptureDeviceHandle();

    if (!handle.hasValue())
        return; // No microphone

    za::CaptureDevice captureDeviceA{*handle};
    za::CaptureDevice captureDeviceB{*handle};

    CountingRecorder recorder;

    SECTION("Stop without start")
    {
        CHECK(recorder.stop());
        CHECK(recorder.stopCount == 0);
    }

    SECTION("Start twice")
    {
        CHECK(recorder.start(captureDeviceA));
        CHECK(!recorder.start(captureDeviceA));
        CHECK(!recorder.start(captureDeviceB));
        CHECK(recorder.startCount == 1);

        CHECK(recorder.stop());
        CHECK(recorder.stopCount == 1);

        // The first device must have been stopped, or it could not be used again
        CHECK(recorder.start(captureDeviceA));
        CHECK(recorder.stop());
        CHECK(recorder.start(captureDeviceB));
        CHECK(recorder.stop());
        CHECK(recorder.startCount == 3);
        CHECK(recorder.stopCount == 3);

        CHECK(recorder.stop());
        CHECK(recorder.stopCount == 3);
    }

    SECTION("Device stopped by itself")
    {
        CHECK(recorder.start(captureDeviceA));

        // Stops the device without the recorder, like a device that was unplugged
        CHECK(captureDeviceA.setSampleRate(22'050));

        CHECK(!recorder.start(captureDeviceA));
        CHECK(recorder.startCount == 1);

        CHECK(recorder.stop());
        CHECK(recorder.stopCount == 1);
        CHECK(recorder.stop());
        CHECK(recorder.stopCount == 1);

        CHECK(recorder.start(captureDeviceA));
        CHECK(recorder.stop());
        CHECK(recorder.stopCount == 2);
    }

    SECTION("Start on a device that is in use")
    {
        CountingRecorder otherRecorder;

        CHECK(recorder.start(captureDeviceA));
        CHECK(!otherRecorder.start(captureDeviceA));
        CHECK(otherRecorder.startCount == 0);
        CHECK(otherRecorder.start(captureDeviceB));
        CHECK(otherRecorder.stop());
        CHECK(recorder.stop());
    }
}
