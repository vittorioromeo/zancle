file(GLOB WINDOW_SRC CONFIGURE_DEPENDS "*.cpp" "*.hpp" "*.inl")
zancle_add_test(test-zancle-window SOURCES ${WINDOW_SRC} DEPENDS Zancle::Window Zancle::GLUtils) # `TestContext` uses `priv::GlContext`

# Some tests inject SDL events, which only works if they share the SDL instance of `zancle-window`
if(NOT BUILD_SHARED_LIBS)
    target_link_libraries(test-zancle-window PRIVATE SDL3::SDL3)
    target_compile_definitions(test-zancle-window PRIVATE ZA_TEST_SDL_EVENTS)
endif()

target_include_directories(test-zancle-window PRIVATE "${PROJECT_SOURCE_DIR}/src")
