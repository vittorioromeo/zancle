// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Audio/CaptureDevice.hpp"

#include "Zancle/Audio/AudioContext.hpp"
#include "Zancle/Audio/CaptureDeviceHandle.hpp"
#include "Zancle/Audio/ChannelMap.hpp"
#include "Zancle/Audio/Priv/MiniaudioUtils.hpp"
#include "Zancle/Audio/SoundChannel.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/Concurrency/Thread.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/Macros.hpp"
#include "Zancle/Base/SizeT.hpp"

#include <miniaudio.h>


namespace za
{
////////////////////////////////////////////////////////////
struct CaptureDevice::Impl
{
    static void maDeviceDataCallback(ma_device* device, void*, const void* input, ma_uint32 frameCount)
    {
        auto& impl = *static_cast<Impl*>(device->pUserData);

        // A miniaudio device cannot be stopped from its own callback (it deadlocks), so once the derived
        // class wants to stop, the input is ignored until `SoundRecorder::stop` stops the device
        if (impl.stopRequested)
            return;

        // Notify the derived class of the availability of new samples
        ZA_ASSERT(impl.processSamplesFunc != nullptr && "processSamplesFunc callback not registered in capture device");
        ZA_ASSERT(impl.soundRecorder != nullptr && "processSamplesFunc callback user data is null");
        impl.stopRequested = !impl.processSamplesFunc(impl.soundRecorder,
                                                      static_cast<const za::I16*>(input),
                                                      za::SizeT{frameCount} * impl.channelMap.getSize());
    }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
    [[nodiscard]] explicit Impl(
        // NOLINTNEXTLINE(modernize-pass-by-value)
        const CaptureDeviceHandle& theDeviceHandle) :
        captureDeviceHandle(theDeviceHandle)
    {
    }

    ~Impl()
    {
        deinitialize();
    }

    void deinitialize()
    {
        if (deviceInitialized)
        {
            ma_device_uninit(&maDevice);
            deviceInitialized = false;
        }
    }

    [[nodiscard]] bool initialize()
    {
        ma_device_config captureDeviceConfig = ma_device_config_init(ma_device_type_capture);
        captureDeviceConfig.dataCallback     = maDeviceDataCallback;
        captureDeviceConfig.pUserData        = this;
        captureDeviceConfig.capture
            .pDeviceID = &static_cast<const ma_device_info*>(captureDeviceHandle.getMADeviceInfo())->id;
        captureDeviceConfig.capture.channels = static_cast<ma_uint32>(channelMap.getSize());
        captureDeviceConfig.capture.format   = ma_format_s16;
        captureDeviceConfig.sampleRate       = sampleRate;

        if (const auto result = ma_device_init(static_cast<ma_context*>(za::AudioContext::getMAContext()),
                                               &captureDeviceConfig,
                                               &maDevice);
            result != MA_SUCCESS)
            return priv::MiniaudioUtils::fail("initialize the audio device", result);

        deviceInitialized = true;
        return true;
    }

    ////////////////////////////////////////////////////////////
    // Member data
    ////////////////////////////////////////////////////////////
    CaptureDeviceHandle captureDeviceHandle;            //!< Capture device handle
    ma_uint32           sampleRate{44'100u};            //!< Sample rate
    ChannelMap          channelMap{SoundChannel::Mono}; //!< The map of position in sample frame to sound channel

    SoundRecorder*     soundRecorder{nullptr}; //!< Used in the miniaudio device callback
    ProcessSamplesFunc processSamplesFunc{};   //!< Used in the miniaudio device callback
    bool stopRequested{false}; //!< Set by the miniaudio device callback when `processSamplesFunc` returns `false`

    ma_device maDevice;                 //!< miniaudio capture device (one per hardware device)
    bool      deviceInitialized{false}; //!< Whether maDevice has been successfully initialized
};


////////////////////////////////////////////////////////////
// TODO P1: change to a factory returning `za::Optional<CaptureDevice>` so a
//          failed device can never be observed by the caller.
CaptureDevice::CaptureDevice(const CaptureDeviceHandle& playbackDeviceHandle) : m_impl(playbackDeviceHandle)
{
    if (!m_impl->initialize())
        priv::errMsg("Failed to initialize the capture device");
}


////////////////////////////////////////////////////////////
CaptureDevice::~CaptureDevice()
{
    ZA_ASSERT((!m_impl->deviceInitialized || !ma_device_is_started(&m_impl->maDevice)) &&
              "The miniaudio capture device must be stopped before destroying the capture device");
}


////////////////////////////////////////////////////////////
[[nodiscard]] const CaptureDeviceHandle& CaptureDevice::getDeviceHandle() const
{
    return m_impl->captureDeviceHandle;
}


////////////////////////////////////////////////////////////
bool CaptureDevice::setSampleRate(unsigned int sampleRate)
{
    // Store the sample rate and re-initialize if necessary
    if (m_impl->sampleRate == sampleRate)
        return true;

    const auto oldSampleRate = m_impl->sampleRate;
    m_impl->sampleRate       = sampleRate;

    m_impl->deinitialize();
    if (!m_impl->initialize())
    {
        priv::errMsg("Failed to set audio capture device sample rate to {}", sampleRate);

        // Roll back to old config and try to restore the previous device
        m_impl->sampleRate = oldSampleRate;
        if (!m_impl->initialize())
            priv::errMsg("Failed to restore previous audio capture device after failed sample rate change");

        return false;
    }

    return true;
}


////////////////////////////////////////////////////////////
unsigned int CaptureDevice::getSampleRate() const
{
    return m_impl->sampleRate;
}


////////////////////////////////////////////////////////////
[[nodiscard]] bool CaptureDevice::isDeviceInitialized() const
{
    return m_impl->deviceInitialized;
}


////////////////////////////////////////////////////////////
[[nodiscard]] bool CaptureDevice::isDeviceStarted() const
{
    return ma_device_is_started(&m_impl->maDevice);
}


////////////////////////////////////////////////////////////
[[nodiscard]] bool CaptureDevice::startDevice()
{
    ZA_ASSERT(isDeviceInitialized() && "Attempted to start an uninitialized audio capture device");
    ZA_ASSERT(!isDeviceStarted() && "Attempted to start an already started audio capture device");

    if (const auto result = ma_device_start(&m_impl->maDevice); result != MA_SUCCESS)
        return priv::MiniaudioUtils::fail("start audio capture device", result);

    return true;
}


////////////////////////////////////////////////////////////
[[nodiscard]] bool CaptureDevice::stopDevice()
{
    ZA_ASSERT(isDeviceInitialized() && "Attempted to stop an uninitialized audio capture device");

    if (const auto result = ma_device_stop(&m_impl->maDevice); result != MA_SUCCESS)
        return priv::MiniaudioUtils::fail("stop audio capture device", result);

    // Once a device has stopped by itself, miniaudio's stop event stays signaled, and every later
    // `ma_device_stop` returns while the device is still stopping and its callback may still run.
    // Do not wait for ever: a device that stops by itself during `ma_device_stop` keeps the state "stopping".
    for (int i = 0; i < 1000 && ma_device_get_state(&m_impl->maDevice) != ma_device_state_stopped; ++i)
        ThisThread::sleepFor(za::milliseconds(1));

    return true;
}


////////////////////////////////////////////////////////////
bool CaptureDevice::setChannelCount(unsigned int channelCount)
{
    // We only bother supporting mono/stereo recording for now
    if (channelCount < 1 || channelCount > 2)
    {
        priv::errMsg("Unsupported channel count: {} Currently only mono (1) and stereo (2) recording is supported.",
                     channelCount);

        return false;
    }

    // Store the channel count and re-initialize if necessary
    if (m_impl->channelMap.getSize() == channelCount)
        return true;

    auto oldChannelMap = ZA_MOVE(m_impl->channelMap);

    // We only bother supporting mono/stereo recording for now
    if (channelCount == 1)
        m_impl->channelMap = {SoundChannel::Mono};
    else if (channelCount == 2)
        m_impl->channelMap = {SoundChannel::FrontLeft, SoundChannel::FrontRight};

    m_impl->deinitialize();
    if (!m_impl->initialize())
    {
        priv::errMsg("Failed to set audio capture device channel count to {}", channelCount);

        // Roll back to old config and try to restore the previous device
        m_impl->channelMap = ZA_MOVE(oldChannelMap);

        if (!m_impl->initialize())
            priv::errMsg("Failed to restore previous audio capture device after failed channel count change");

        return false;
    }

    return true;
}


////////////////////////////////////////////////////////////
unsigned int CaptureDevice::getChannelCount() const
{
    return static_cast<unsigned int>(m_impl->channelMap.getSize());
}


////////////////////////////////////////////////////////////
const ChannelMap& CaptureDevice::getChannelMap() const
{
    return m_impl->channelMap;
}


////////////////////////////////////////////////////////////
const char* CaptureDevice::getName() const
{
    return m_impl->captureDeviceHandle.getName();
}


////////////////////////////////////////////////////////////
bool CaptureDevice::isDefault() const
{
    return m_impl->captureDeviceHandle.isDefault();
}


////////////////////////////////////////////////////////////
void CaptureDevice::setProcessSamplesFunc(SoundRecorder* soundRecorder, ProcessSamplesFunc processSamplesFunc)
{
    m_impl->soundRecorder      = soundRecorder;
    m_impl->processSamplesFunc = processSamplesFunc;
    m_impl->stopRequested      = false;
}

} // namespace za
