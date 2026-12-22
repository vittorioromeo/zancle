// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Audio/SoundRecorder.hpp"

#include "Zancle/Audio/CaptureDevice.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/Lifetime/LifetimeDependant.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/SizeT.hpp"

#include <miniaudio.h>


namespace za
{
////////////////////////////////////////////////////////////
SoundRecorder::SoundRecorder() = default;


////////////////////////////////////////////////////////////
SoundRecorder::~SoundRecorder()
{
    ZA_ASSERT(m_lastCaptureDevice == nullptr &&
              "The sound recorder must be stopped before destroying the capture device");
}


////////////////////////////////////////////////////////////
bool SoundRecorder::start(CaptureDevice& captureDevice, unsigned int sampleRate)
{
    // Only `stop()` can end a capture, and it only knows about the most recent capture device
    if (m_lastCaptureDevice != nullptr)
    {
        priv::errMsg("Trying to start a sound recorder that was not stopped, call `stop()` first");
        return false;
    }

    // Check that another capture is not already running, as changing the sample rate would end it
    if (captureDevice.isDeviceInitialized() && captureDevice.isDeviceStarted())
    {
        priv::errMsg("Trying to start sound recorder, but another capture is already running");
        return false;
    }

    // Store the sample rate and re-initialize if necessary
    if (!captureDevice.setSampleRate(sampleRate))
        return false;

    // Ensure we have a capture device
    if (!captureDevice.isDeviceInitialized())
    {
        priv::errMsg("Trying to start sound recorder, but no device available");
        return false;
    }

    // Notify derived class
    if (!onStart(captureDevice))
        return false;

    // Register callback before starting the device to prevent a race where
    // the audio thread invokes the callback before it has been set.
    captureDevice.setProcessSamplesFunc(this, [](void* userData, const za::I16* samples, za::SizeT sampleCount) {
        return static_cast<SoundRecorder*>(userData)->onProcessSamples(samples, sampleCount);
    });

    // Start the capture
    if (!captureDevice.startDevice())
    {
        captureDevice.setProcessSamplesFunc(nullptr, nullptr);
        priv::errMsg("Failed to start sound recorder");
        return false;
    }

    m_lastCaptureDevice = &captureDevice;
    ZA_LIFETIME_UPDATE_DEPENDENCY(this, CaptureDevice, m_lastCaptureDevice);

    return true;
}


////////////////////////////////////////////////////////////
bool SoundRecorder::stop()
{
    if (m_lastCaptureDevice == nullptr) // Already stopped
        return true;

    auto* const savedCaptureDevice = m_lastCaptureDevice;
    m_lastCaptureDevice            = nullptr;

    // Stop the device before clearing the callback to prevent a race where
    // the audio thread invokes a null callback. ma_device_stop is synchronous,
    // so no more callbacks will fire after it returns. It has nothing to do if
    // the device has stopped by itself, for example because it was unplugged.
    if (savedCaptureDevice->isDeviceInitialized() && !savedCaptureDevice->stopDevice())
    {
        savedCaptureDevice->setProcessSamplesFunc(nullptr, nullptr);
        priv::errMsg("Failed to stop sound recorder");
        return false;
    }

    savedCaptureDevice->setProcessSamplesFunc(nullptr, nullptr);

    // Notify derived class
    return onStop(*savedCaptureDevice);
}


////////////////////////////////////////////////////////////
bool SoundRecorder::onStart(CaptureDevice&)
{
    return true;
}


////////////////////////////////////////////////////////////
bool SoundRecorder::onStop(CaptureDevice&)
{
    return true;
}

} // namespace za
