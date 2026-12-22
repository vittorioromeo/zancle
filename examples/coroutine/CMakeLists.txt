# all source files
set(SRC Coroutine.cpp)

# define the coroutine target
zancle_add_example(coroutine GUI_APP
                 SOURCES ${SRC}
                 DEPENDS Zancle::Graphics)
