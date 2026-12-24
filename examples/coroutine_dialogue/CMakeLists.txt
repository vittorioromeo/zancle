# all source files
set(SRC CoroutineDialogue.cpp)

# define the coroutine_dialogue target
zancle_add_example(coroutine_dialogue GUI_APP
                 SOURCES ${SRC}
                 DEPENDS Zancle::Graphics)
