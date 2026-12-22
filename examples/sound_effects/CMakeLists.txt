# all source files
set(SRC SoundEffects.cpp)

# define the sound_effects target
zancle_add_example(sound_effects GUI_APP
                 SOURCES ${SRC}
                 DEPENDS Zancle::Audio Zancle::Graphics)
