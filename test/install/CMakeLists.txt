cmake_minimum_required(VERSION 3.28)
project(test-zancle-install CXX)

# This skips the find_package call when building via add_subdirectory since that will fail under those circumstances
if(PROJECT_IS_TOP_LEVEL)
    if(NOT BUILD_SHARED_LIBS)
        set(ZA_STATIC_LIBRARIES ON)
    endif()

    find_package(Zancle 3.1.0 EXACT CONFIG REQUIRED COMPONENTS ImGui Graphics Network Audio)
endif()

add_executable(test-zancle-install Install.cpp)
target_link_libraries(test-zancle-install PRIVATE Zancle::ImGui Zancle::Graphics Zancle::Network Zancle::Audio)

if (ZA_ENABLE_PCH)
    target_precompile_headers(test-zancle-install REUSE_FROM zancle-system)
endif()

if(ZA_USE_STATIC_STD_LIBS)
    set_target_properties(test-zancle-install PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

