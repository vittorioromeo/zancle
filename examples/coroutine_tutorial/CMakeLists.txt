# all source files
set(SRC CoroutineTutorial.cpp)

# define the coroutine_tutorial target
zancle_add_example(coroutine_tutorial GUI_APP
                 SOURCES ${SRC}
                 DEPENDS Zancle::Graphics)
