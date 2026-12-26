add_subdirectory(install)
set_target_warnings(test-zancle-install)

set(TEST_SRCROOT ${PROJECT_SOURCE_DIR}/test)
file(GLOB TEST_UTILITIES_SRC CONFIGURE_DEPENDS
    "${TEST_SRCROOT}/TestUtilities/*.cpp"
    "${TEST_SRCROOT}/TestUtilities/*.hpp"
    "${TEST_SRCROOT}/TestUtilities/*.inl"
    "${TEST_SRCROOT}/TestUtilities/Tst/*.cpp"
    "${TEST_SRCROOT}/TestUtilities/Tst/*.hpp"
    "${TEST_SRCROOT}/TestUtilities/Tst/Detail/*.hpp"
)

add_library(zancle-test-main STATIC ${TEST_UTILITIES_SRC})
target_include_directories(zancle-test-main PUBLIC TestUtilities)

set_target_warnings(zancle-test-main)

target_link_libraries(zancle-test-main PUBLIC Zancle::System)

# enable precompiled headers
if (ZA_ENABLE_PCH)
    message(VERBOSE "enabling PCH for zancle-test-main")
    target_precompile_headers(zancle-test-main REUSE_FROM zancle-system)
    target_link_libraries(zancle-test-main PRIVATE Threads::Threads)
endif()

# set the target flags to use the appropriate C++ standard library
zancle_set_stdlib(zancle-test-main)

zancle_set_option(ZA_RUN_DISPLAY_TESTS ON BOOL "ON to run tests that require a display, OFF to ignore it")
zancle_set_option(ZA_RUN_AUDIO_DEVICE_TESTS ON BOOL "ON to run tests that require an audio device, OFF to ignore it")

# Test toggles are carried on `zancle-test-main` and PUBLIC-propagated to each
# test executable (which PRIVATE-links this target).
target_compile_definitions(zancle-test-main PUBLIC
    $<$<BOOL:${ZA_RUN_DISPLAY_TESTS}>:ZA_RUN_DISPLAY_TESTS>
    $<$<BOOL:${ZA_RUN_AUDIO_DEVICE_TESTS}>:ZA_RUN_AUDIO_DEVICE_TESTS>
    $<$<BOOL:${ZA_USE_MESA3D}>:ZA_TEST_MESA3D> # turns off the few checks that the version of cmake/Mesa3D.cmake cannot pass
    ZA_RUN_CONNECTION_TESTS
    ZA_RUN_LOOPBACK_TESTS
)

add_subdirectory(Audio)
add_subdirectory(Base)
add_subdirectory(GLUtils)
add_subdirectory(Graphics)
add_subdirectory(ImGui)
add_subdirectory(Network)
add_subdirectory(System)
add_subdirectory(Window)

if(ZA_ENABLE_COVERAGE AND ZA_OS_WINDOWS AND NOT ZA_COMPILER_GCC)
    # Try to find and use OpenCppCoverage for coverage reporting when building with MSVC
    find_program(OpenCppCoverage_BINARY "OpenCppCoverage.exe")

    if(OpenCppCoverage_BINARY)
        execute_process(COMMAND "${OpenCppCoverage_BINARY}" --help ERROR_VARIABLE OpenCppCoverage_HELP_OUTPUT OUTPUT_QUIET)

        if(OpenCppCoverage_HELP_OUTPUT MATCHES "OpenCppCoverage Version: ([.0-9]+)")
            set(OpenCppCoverage_VERSION "${CMAKE_MATCH_1}")
        endif()
    endif()

    include(FindPackageHandleStandardArgs)

    find_package_handle_standard_args(OpenCppCoverage
        REQUIRED_VARS OpenCppCoverage_BINARY
        VERSION_VAR OpenCppCoverage_VERSION
    )
endif()

if(ZA_ENABLE_COVERAGE AND OpenCppCoverage_FOUND)
    # Use OpenCppCoverage
    message(STATUS "Using OpenCppCoverage to generate coverage report")

    string(REPLACE "/" "\\" COVERAGE_EXCLUDE "${CMAKE_CTEST_COMMAND}")
    string(REPLACE "/" "\\" COVERAGE_SRC "${PROJECT_SOURCE_DIR}/src")
    string(REPLACE "/" "\\" COVERAGE_INCLUDE "${PROJECT_SOURCE_DIR}/include")

    # We need to patch the OpenCppCoverage output to remove path prefixes so Coveralls doesn't get confused
    cmake_path(GET PROJECT_SOURCE_DIR ROOT_NAME COVERAGE_ROOT_NAME)
    string(REPLACE "/" "\\\\" COVERAGE_PATH_PREFIX "${PROJECT_SOURCE_DIR}/")
    string(REPLACE "${COVERAGE_ROOT_NAME}\\\\" "" COVERAGE_PATH_PREFIX "${COVERAGE_PATH_PREFIX}")

    file(WRITE "${PROJECT_BINARY_DIR}/patch_coverage.cmake"
         "file(READ \"${PROJECT_BINARY_DIR}/coverage.out\" COVERAGE_OUT)\n\
         string(REPLACE \"${COVERAGE_PATH_PREFIX}\" \"\" COVERAGE_OUT \"\${COVERAGE_OUT}\")\n\
         string(REPLACE \"${COVERAGE_ROOT_NAME}\" \".\" COVERAGE_OUT \"\${COVERAGE_OUT}\")\n\
         file(WRITE \"${PROJECT_BINARY_DIR}/coverage.out\" \"\${COVERAGE_OUT}\")\n")

    set(COVERAGE_PREFIX ${OpenCppCoverage_BINARY} --quiet --export_type cobertura:${PROJECT_BINARY_DIR}/coverage.out --cover_children --excluded_modules "${COVERAGE_EXCLUDE}" --sources "${COVERAGE_SRC}" --sources "${COVERAGE_INCLUDE}" --)
else()
    # On all other systems, we just run an empty script
    file(WRITE "${PROJECT_BINARY_DIR}/patch_coverage.cmake" "")
endif()

# Convenience for building and running tests in a single command
include(ProcessorCount)
ProcessorCount(ZA_RUNTESTS_PARALLEL)
if(ZA_RUNTESTS_PARALLEL EQUAL 0)
    set(ZA_RUNTESTS_PARALLEL 1)
endif()

add_custom_target(runtests DEPENDS test-zancle-base test-zancle-system test-zancle-glutils test-zancle-window test-zancle-graphics test-zancle-imgui test-zancle-network test-zancle-audio)

add_custom_command(TARGET runtests
                   COMMENT "Run tests"
                   POST_BUILD
                   COMMAND ${COVERAGE_PREFIX} ${CMAKE_CTEST_COMMAND} --output-on-failure --parallel ${ZA_RUNTESTS_PARALLEL} -C $<CONFIG>
                   COMMAND ${CMAKE_COMMAND} -P "${PROJECT_BINARY_DIR}/patch_coverage.cmake"
                   VERBATIM)

# Optional manual benchmark. Instrumenting the same SDL and GLAD instances requires static linking.
if(NOT BUILD_SHARED_LIBS AND NOT ZA_OPENGL_ES AND TARGET SDL3::SDL3)
    add_executable(zancle-frame-costs EXCLUDE_FROM_ALL benchmarks/FrameCosts.cpp)
    target_include_directories(zancle-frame-costs PRIVATE "${PROJECT_SOURCE_DIR}/src")
    target_link_libraries(zancle-frame-costs PRIVATE Zancle::ImGui ImGui::ImGui Zancle::Network SDL3::SDL3 zancle-glad-headers)
endif()

if(NOT BUILD_SHARED_LIBS AND NOT ZA_OS_EMSCRIPTEN)
    add_executable(zancle-audio-costs EXCLUDE_FROM_ALL benchmarks/AudioMixer.cpp
                   "${PROJECT_SOURCE_DIR}/src/Zancle/Audio/Miniaudio.cpp")
    target_include_directories(zancle-audio-costs PRIVATE "${PROJECT_SOURCE_DIR}/src"
                               "${PROJECT_SOURCE_DIR}/extlibs/headers/miniaudio")
    target_compile_definitions(zancle-audio-costs PRIVATE MA_ENABLE_ONLY_SPECIFIC_BACKENDS MA_ENABLE_NULL)
    target_link_libraries(zancle-audio-costs PRIVATE Zancle::Audio)
endif()
