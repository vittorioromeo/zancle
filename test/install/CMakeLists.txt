# Checks that another project can use an installed Zancle with nothing but `find_package` and `target_link_libraries`:
#   cmake --install <build folder of Zancle> --prefix <prefix>
#   cmake -S test/install -B <folder> -DCMAKE_PREFIX_PATH=<prefix> -DCMAKE_BUILD_TYPE=<that of Zancle>
#   cmake --build <folder>
#   ctest --test-dir <folder> --output-on-failure
cmake_minimum_required(VERSION 3.28)
project(test-zancle-install CXX)

set(components Audio GLUtils Graphics ImGui Network System Window)
if(WIN32)
    list(APPEND components Main)
endif()

# This skips the find_package call when building via add_subdirectory since that will fail under those circumstances
if(PROJECT_IS_TOP_LEVEL)
    find_package(Zancle 3.1.0 EXACT CONFIG REQUIRED COMPONENTS ${components})

    enable_testing()
    add_test(NAME test-zancle-install COMMAND test-zancle-install)

    add_executable(test-zancle-install-window Window.cpp)
    target_link_libraries(test-zancle-install-window PRIVATE Zancle::Window)
    add_test(NAME test-zancle-install-window COMMAND test-zancle-install-window)
endif()

list(TRANSFORM components PREPEND Zancle::)
add_executable(test-zancle-install WIN32 Install.cpp)
target_link_libraries(test-zancle-install PRIVATE
    ${components}
    $<TARGET_NAME_IF_EXISTS:ImGui::ImGui>) # only exists in the build of Zancle: `imgui.h` has a folder of its own there

if (ZA_ENABLE_PCH)
    target_precompile_headers(test-zancle-install REUSE_FROM zancle-system)
endif()

if(ZA_USE_STATIC_STD_LIBS)
    set_target_properties(test-zancle-install PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
