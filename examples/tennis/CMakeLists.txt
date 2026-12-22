# all source files
set(SRC Tennis.cpp)

# define the tennis target
zancle_add_example(tennis GUI_APP
                 SOURCES ${SRC}
                 DEPENDS Zancle::Audio Zancle::Graphics)
