// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Audio/Priv/MiniaudioSoundSource.hpp"

#include "Zancle/Audio/AudioSettings.hpp"
#include "Zancle/Audio/EffectProcessor.hpp"
#include "Zancle/Audio/Priv/MiniaudioUtils.hpp"
#include "Zancle/Audio/Priv/SoundBase.hpp"

#include "Zancle/Geometry/Angle.hpp"
#include "Zancle/Geometry/Vec3.hpp"

#include "Zancle/Math/Clamp.hpp"

#include "Zancle/Base/Assert.hpp"

#include <miniaudio.h>


namespace za::priv
{
////////////////////////////////////////////////////////////
struct MiniaudioSoundSource::Impl
{
    AudioSettings audioSettings;
};


////////////////////////////////////////////////////////////
MiniaudioSoundSource::MiniaudioSoundSource()                                           = default;
MiniaudioSoundSource::MiniaudioSoundSource(const MiniaudioSoundSource&)                = default;
MiniaudioSoundSource::MiniaudioSoundSource(MiniaudioSoundSource&&) noexcept            = default;
MiniaudioSoundSource& MiniaudioSoundSource::operator=(const MiniaudioSoundSource& rhs) = default;
MiniaudioSoundSource& MiniaudioSoundSource::operator=(MiniaudioSoundSource&&) noexcept = default;
MiniaudioSoundSource::~MiniaudioSoundSource()                                          = default;


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::setPitch(const float pitch)
{
    m_impl->audioSettings.pitch = pitch;
    ma_sound_set_pitch(&getSoundBase().getSound(), pitch);
}


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::setPan(const float pan)
{
    m_impl->audioSettings.pan = pan;
    ma_sound_set_pan(&getSoundBase().getSound(), pan);
}


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::setVolume(const float volume)
{
    ZA_ASSERT(volume >= 0.f && volume <= 1.f);
    m_impl->audioSettings.volume = volume;
    ma_sound_set_volume(&getSoundBase().getSound(), volume);
}


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::setSpatializationEnabled(const bool spatializationEnabled)
{
    m_impl->audioSettings.spatializationEnabled = spatializationEnabled;
    ma_sound_set_spatialization_enabled(&getSoundBase().getSound(), spatializationEnabled ? MA_TRUE : MA_FALSE);
}


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::setPosition(const Vec3f& position)
{
    m_impl->audioSettings.position = position;
    ma_sound_set_position(&getSoundBase().getSound(), position.x, position.y, position.z);
}


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::setDirection(const Vec3f& direction)
{
    m_impl->audioSettings.direction = direction;
    ma_sound_set_direction(&getSoundBase().getSound(), direction.x, direction.y, direction.z);
}


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::setCone(const Cone& cone)
{
    m_impl->audioSettings.cone = cone;

    ma_sound_set_cone(&getSoundBase().getSound(),
                      za::clamp(cone.innerAngle, Angle::Zero, Angle::Full).asRadians(),
                      za::clamp(cone.outerAngle, Angle::Zero, Angle::Full).asRadians(),
                      cone.outerGain);
}


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::setVelocity(const Vec3f& velocity)
{
    m_impl->audioSettings.velocity = velocity;
    ma_sound_set_velocity(&getSoundBase().getSound(), velocity.x, velocity.y, velocity.z);
}


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::setDopplerFactor(const float dopplerFactor)
{
    m_impl->audioSettings.dopplerFactor = dopplerFactor;
    ma_sound_set_doppler_factor(&getSoundBase().getSound(), dopplerFactor);
}


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::setDirectionalAttenuationFactor(const float directionalAttenuationFactor)
{
    m_impl->audioSettings.directionalAttenuationFactor = directionalAttenuationFactor;
    ma_sound_set_directional_attenuation_factor(&getSoundBase().getSound(), directionalAttenuationFactor);
}


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::setRelativeToListener(const bool relativeToListener)
{
    m_impl->audioSettings.positioning = relativeToListener ? AudioSettings::Positioning::Relative
                                                           : AudioSettings::Positioning::Absolute;

    ma_sound_set_positioning(&getSoundBase().getSound(),
                             relativeToListener ? ma_positioning_relative : ma_positioning_absolute);
}


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::setMinDistance(const float minDistance)
{
    m_impl->audioSettings.minDistance = minDistance;
    ma_sound_set_min_distance(&getSoundBase().getSound(), minDistance);
}


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::setMaxDistance(const float maxDistance)
{
    m_impl->audioSettings.maxDistance = maxDistance;
    ma_sound_set_max_distance(&getSoundBase().getSound(), maxDistance);
}


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::setMinGain(const float minGain)
{
    m_impl->audioSettings.minGain = minGain;
    ma_sound_set_min_gain(&getSoundBase().getSound(), minGain);
}


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::setMaxGain(const float maxGain)
{
    m_impl->audioSettings.maxGain = maxGain;
    ma_sound_set_max_gain(&getSoundBase().getSound(), maxGain);
}


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::setAttenuation(const float attenuation)
{
    m_impl->audioSettings.attenuation = attenuation;
    ma_sound_set_rolloff(&getSoundBase().getSound(), attenuation);
}


////////////////////////////////////////////////////////////
bool MiniaudioSoundSource::setEffectProcessor(EffectProcessor effectProcessor)
{
    return getSoundBase().setAndConnectEffectProcessor(ZA_MOVE(effectProcessor));
}


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::setLooping(const bool loop)
{
    m_impl->audioSettings.looping = loop;
    ma_sound_set_looping(&getSoundBase().getSound(), loop ? MA_TRUE : MA_FALSE);
}


////////////////////////////////////////////////////////////
float MiniaudioSoundSource::getPitch() const
{
    return m_impl->audioSettings.pitch;
}


////////////////////////////////////////////////////////////
float MiniaudioSoundSource::getPan() const
{
    return m_impl->audioSettings.pan;
}


////////////////////////////////////////////////////////////
float MiniaudioSoundSource::getVolume() const
{
    const float result = m_impl->audioSettings.volume;
    ZA_ASSERT(result >= 0.f && result <= 1.f);
    return result;
}


////////////////////////////////////////////////////////////
bool MiniaudioSoundSource::isSpatializationEnabled() const
{
    return m_impl->audioSettings.spatializationEnabled;
}


////////////////////////////////////////////////////////////
Vec3f MiniaudioSoundSource::getPosition() const
{
    return m_impl->audioSettings.position;
}


////////////////////////////////////////////////////////////
Vec3f MiniaudioSoundSource::getDirection() const
{
    return m_impl->audioSettings.direction;
}


////////////////////////////////////////////////////////////
MiniaudioSoundSource::Cone MiniaudioSoundSource::getCone() const
{
    return m_impl->audioSettings.cone;
}


////////////////////////////////////////////////////////////
Vec3f MiniaudioSoundSource::getVelocity() const
{
    return m_impl->audioSettings.velocity;
}


////////////////////////////////////////////////////////////
float MiniaudioSoundSource::getDopplerFactor() const
{
    return m_impl->audioSettings.dopplerFactor;
}


////////////////////////////////////////////////////////////
float MiniaudioSoundSource::getDirectionalAttenuationFactor() const
{
    return m_impl->audioSettings.directionalAttenuationFactor;
}


////////////////////////////////////////////////////////////
bool MiniaudioSoundSource::isRelativeToListener() const
{
    return m_impl->audioSettings.positioning == AudioSettings::Positioning::Relative;
}


////////////////////////////////////////////////////////////
float MiniaudioSoundSource::getMinDistance() const
{
    return m_impl->audioSettings.minDistance;
}


////////////////////////////////////////////////////////////
float MiniaudioSoundSource::getMaxDistance() const
{
    return m_impl->audioSettings.maxDistance;
}


////////////////////////////////////////////////////////////
float MiniaudioSoundSource::getMinGain() const
{
    return m_impl->audioSettings.minGain;
}


////////////////////////////////////////////////////////////
float MiniaudioSoundSource::getMaxGain() const
{
    return m_impl->audioSettings.maxGain;
}


////////////////////////////////////////////////////////////
float MiniaudioSoundSource::getAttenuation() const
{
    return m_impl->audioSettings.attenuation;
}


////////////////////////////////////////////////////////////
const EffectProcessor& MiniaudioSoundSource::getEffectProcessor() const
{
    return getSoundBase().effectProcessor;
}


////////////////////////////////////////////////////////////
bool MiniaudioSoundSource::isLooping() const
{
    // Also called by the audio thread, and only the flag in the `ma_sound` is atomic
    return static_cast<bool>(ma_sound_is_looping(&getSoundBase().sound));
}


////////////////////////////////////////////////////////////
void MiniaudioSoundSource::applyAudioSettings(const AudioSettings& settings)
{
    m_impl->audioSettings = settings;
    getSoundBase().applyAudioSettings(settings);
}


////////////////////////////////////////////////////////////
Time MiniaudioSoundSource::getPlayingOffset() const
{
    return MiniaudioUtils::getPlayingOffset(getSoundBase().getSound()).value();
}


////////////////////////////////////////////////////////////
bool MiniaudioSoundSource::resume()
{
    ma_sound& sound = getSoundBase().sound;

    // A sound that reached its end is only stopped by the next audio callback, and still counts as playing until
    // then. Stop it here, otherwise that callback would also stop the playback that is being started.
    if (ma_sound_at_end(&sound))
        ma_sound_stop(&sound);

    if (isPlaying())
        return true;

    if (const ma_result result = ma_sound_start(&sound); result != MA_SUCCESS)
        return MiniaudioUtils::fail("start playing audio source", result);

    return true;
}


////////////////////////////////////////////////////////////
bool MiniaudioSoundSource::pause()
{
    if (!isPlaying())
        return true;

    if (const ma_result result = ma_sound_stop(&getSoundBase().sound); result != MA_SUCCESS)
        return MiniaudioUtils::fail("stop playing audio source", result);

    return true;
}


////////////////////////////////////////////////////////////
bool MiniaudioSoundSource::isPlaying() const
{
    return static_cast<bool>(ma_sound_is_playing(&getSoundBase().sound));
}


////////////////////////////////////////////////////////////
bool MiniaudioSoundSource::play(const Time playingOffset)
{
    setPlayingOffset(playingOffset);
    return resume();
}


////////////////////////////////////////////////////////////
bool MiniaudioSoundSource::stop()
{
    // Pause first: an audio callback in between would play the beginning of the sound
    const bool paused = pause();
    setPlayingOffset(Time{});
    return paused;
}

} // namespace za::priv
