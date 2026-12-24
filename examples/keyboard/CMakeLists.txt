# all source files
set(SRC Keyboard.cpp)

# define the keyboard target
zancle_add_example(keyboard GUI_APP
                 SOURCES ${SRC}
                 DEPENDS Zancle::Audio Zancle::Graphics)
