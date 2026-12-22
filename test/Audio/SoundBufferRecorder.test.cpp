#include "Zancle/Audio/SoundBufferRecorder.hpp"

#include "Zancle/Audio/AudioContext.hpp"
#include "Zancle/Audio/CaptureDevice.hpp"

// Other 1st party headers
#include "AudioUtil.hpp"
#include "Tst/Tst.hpp"

#include "Zancle/Audio/SoundBuffer.hpp"

#include "Zancle/Concurrency/Atomic.hpp"
#include "Zancle/Concurrency/Thread.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/SizeT.hpp"

#include "Zancle/Trait/IsCopyAssignable.hpp"
#include "Zancle/Trait/IsCopyConstructible.hpp"
#include "Zancle/Trait/IsNothrowMoveAssignable.hpp"
#include "Zancle/Trait/IsNothrowMoveConstructible.hpp"


static_assert(!ZA_IS_COPY_CONSTRUCTIBLE(za::SoundBufferRecorder));
static_assert(!ZA_IS_COPY_ASSIGNABLE(za::SoundBufferRecorder));
static_assert(!ZA_IS_NOTHROW_MOVE_CONSTRUCTIBLE(za::SoundBufferRecorder));
static_assert(!ZA_IS_NOTHROW_MOVE_ASSIGNABLE(za::SoundBufferRecorder));


namespace
{
////////////////////////////////////////////////////////////
struct NotifyingRecorder : za::SoundBufferRecorder
{
    ~NotifyingRecorder() override
    {
        (void)stop();
    }

    bool onProcessSamples(const za::I16* samples, za::SizeT sampleCount) override
    {
        const bool result = za::SoundBufferRecorder::onProcessSamples(samples, sampleCount);
        hasSamples.storeRelease(true);
        return result;
    }

    za::Atomic<bool> hasSamples{false};
};

} // namespace


TEST_CASE("[Audio] za::SoundBufferRecorder" * tst::skip(skipAudioDeviceTests))
{
    auto       audioContext = za::AudioContext::create().value();
    const auto handle       = za::AudioContext::getDefaultCaptureDeviceHandle();

    if (!handle.hasValue())
        return; // No microphone

    za::CaptureDevice captureDevice{*handle};

    SECTION("Device stopped by itself")
    {
        NotifyingRecorder recorder;
        CHECK(recorder.start(captureDevice));

        for (int i = 0; i < 1000 && !recorder.hasSamples.loadAcquire(); ++i)
            za::ThisThread::sleepFor(za::milliseconds(10));

        REQUIRE(recorder.hasSamples.loadAcquire());

        // Stops the device without the recorder, like a device that was unplugged
        CHECK(captureDevice.setSampleRate(22'050));

        REQUIRE(recorder.stop());
        CHECK(recorder.getBuffer().getSampleCount() > 0);
    }
}
