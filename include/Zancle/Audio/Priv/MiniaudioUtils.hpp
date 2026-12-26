#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Audio/SoundChannel.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Base/IntTypes.hpp"


////////////////////////////////////////////////////////////
// Forward declarations
////////////////////////////////////////////////////////////
struct ma_sound;
using ma_sound_end_proc = void (*)(void*, ma_sound*);


namespace za
{
class Time;
} // namespace za


namespace za::priv::MiniaudioUtils
{
////////////////////////////////////////////////////////////
[[nodiscard]] za::U8                soundChannelToMiniaudioChannel(SoundChannel soundChannel);
[[nodiscard]] SoundChannel          miniaudioChannelToSoundChannel(za::U8 soundChannel);
[[nodiscard]] Time                  framesToTime(za::U64 frameCount, unsigned int sampleRate);
[[nodiscard]] za::Optional<Time>    getPlayingOffset(ma_sound& sound);
[[nodiscard]] za::U64               timeToFrames(Time timeOffset, unsigned int sampleRate);
void                                requestSeek(ma_sound& sound, Time timeOffset);
[[gnu::cold]] bool                  fail(const char* what, int maResult);

} // namespace za::priv::MiniaudioUtils
