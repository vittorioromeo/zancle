set(INCROOT ${PROJECT_SOURCE_DIR}/include/Zancle/Window)
set(SRCROOT ${PROJECT_SOURCE_DIR}/src/Zancle/Window)

file(GLOB SRC CONFIGURE_DEPENDS "${INCROOT}/*.hpp" "${INCROOT}/*.inl"  "${SRCROOT}/*.hpp" "${SRCROOT}/*.inl" "${SRCROOT}/*.cpp" "${SRCROOT}/Stub/*.hpp" "${SRCROOT}/Stub/*.cpp")

set(SDL_STATIC ON)
set(SDL_SHARED OFF)

set(SDL_TEST_LIBRARY OFF)
set(SDL_TESTS OFF)
set(SDL_EXAMPLES OFF)

set(SDL_CCACHE ON)

# Users of the static libraries link SDL too, the shared zancle-window contains it
if(NOT BUILD_SHARED_LIBS)
    set(SDL_INSTALL ON)
endif()

set(SDL_AUDIO OFF)
set(SDL_CAMERA OFF)
set(SDL_DIALOG OFF)
set(SDL_FILESYSTEM OFF)
set(SDL_FSOPS OFF)
set(SDL_GPU OFF)
set(SDL_HIDAPI OFF)
set(SDL_LOCALE OFF)
set(SDL_MISC OFF)
set(SDL_POWER OFF)
set(SDL_PROCESS OFF)
set(SDL_RENDER OFF)
set(SDL_SENSOR OFF)
set(SDL_STORAGE OFF)
set(SDL_TRAY OFF)

# The environment variable of the same name is the default, so that it can be set once for all build folders
set(ZA_SDL_SOURCE_DIR "$ENV{ZA_SDL_SOURCE_DIR}" CACHE PATH "Folder with the SDL sources to build, empty to download the version that Zancle is tested with")
if(ZA_SDL_SOURCE_DIR)
    file(TO_CMAKE_PATH "${ZA_SDL_SOURCE_DIR}" CPM_sdl_SOURCE)
endif()

block(PROPAGATE sdl_SOURCE_DIR sdl_ADDED)
    # This SDL can only do what Zancle needs. Install it to a folder of its own, where it does not replace a complete
    # one and other programs do not find it.
    set(CMAKE_INSTALL_LIBDIR "${CMAKE_INSTALL_LIBDIR}/zancle")
    set(CMAKE_INSTALL_INCLUDEDIR "${CMAKE_INSTALL_LIBDIR}/include")
    set(SDL_INSTALL_CMAKEDIR_ROOT "${CMAKE_INSTALL_LIBDIR}/cmake/SDL3")
    set(CMAKE_POLICY_DEFAULT_CMP0126 NEW) # SDL would replace the variable above by its default

    CPMAddPackage(
        NAME sdl
        GITHUB_REPOSITORY vittorioromeo/SDL
        GIT_TAG 6b010e2856c98ab6743d9dc6244cffd987151c32
        SYSTEM TRUE
    )
endblock()

get_directory_property(sdl_version DIRECTORY "${sdl_SOURCE_DIR}" DEFINITION SDL3_VERSION)
message(STATUS "Using SDL ${sdl_version} from ${sdl_SOURCE_DIR}")

if (TARGET SDL3-static)
    get_property(sdl3_include_dirs TARGET SDL3-static PROPERTY INTERFACE_INCLUDE_DIRECTORIES)
    set_property(TARGET SDL3-static PROPERTY INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${sdl3_include_dirs}")
    target_compile_options(SDL3-static PRIVATE "-w" "-pthread")
    set_target_properties(SDL3-static PROPERTIES UNITY_BUILD OFF)
    target_link_libraries(SDL3-static PRIVATE Threads::Threads)

    # Debug and Release can be installed to the same folder, as for the other bundled libraries
    if(sdl_ADDED)
        set_target_properties(SDL3-static PROPERTIES DEBUG_POSTFIX d)
    endif()

    # Linked into the shared zancle-window
    if(BUILD_SHARED_LIBS)
        set_target_properties(SDL3-static PROPERTIES POSITION_INDEPENDENT_CODE ON)
    endif()
endif()

if (TARGET SDL3-dynamic)
    get_property(sdl3_include_dirs TARGET SDL3-dynamic PROPERTY INTERFACE_INCLUDE_DIRECTORIES)
    set_property(TARGET SDL3-dynamic PROPERTY INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${sdl3_include_dirs}")
    target_compile_options(SDL3-dynamic PRIVATE "-w" "-pthread")
    set_target_properties(SDL3-dynamic PROPERTIES UNITY_BUILD OFF)
    target_link_libraries(SDL3-dynamic PRIVATE Threads::Threads)
endif()



# add platform specific sources
if(ZA_OS_WINDOWS)
    set(PLATFORM_SRC
        ${SRCROOT}/Win32/Utils.hpp
        ${SRCROOT}/Win32/Utils.cpp
    )
endif()

# define the zancle-window target
zancle_add_library(Window
                 SOURCES ${SRC} ${PLATFORM_SRC}
                 DEPENDENCIES "Dependencies.cmake.in")

# The installed zancle-window can only refer to SDL if that is installed too. It is not if zancle-window is a shared
# library, which contains it, or if a parent project added SDL without installing it.
get_directory_property(is_sdl_installed DIRECTORY "${sdl_SOURCE_DIR}" DEFINITION SDL_INSTALL)
if(is_sdl_installed)
    set(sdl_library SDL3::SDL3)
else()
    set(sdl_library $<BUILD_INTERFACE:SDL3::SDL3>)
endif()

target_link_libraries(zancle-window PUBLIC Zancle::System PRIVATE ${sdl_library} Zancle::GLUtils)


target_link_libraries(zancle-window PRIVATE $<BUILD_INTERFACE:zancle-glad-headers>)

# When static linking on macOS, we need to add this flag for objective C to work
# https://developer.apple.com/library/archive/qa/qa1490/_index.html
if((NOT BUILD_SHARED_LIBS) AND ZA_OS_MACOS)
    target_link_libraries(zancle-window PRIVATE -ObjC)
endif()

# Vulkan headers
target_include_directories(zancle-window SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/extlibs/headers/vulkan")

# GL backend comes from cmake/PlatformLibs.cmake.
target_link_libraries(zancle-window PRIVATE ${ZA_GL_BACKEND_LIBS})

if(ZA_OS_WINDOWS)
    target_link_libraries(zancle-window PRIVATE ${ZA_WINDOWS_GL_LIBS})
elseif(ZA_OS_MACOS)
    target_link_libraries(zancle-window PRIVATE ${ZA_APPLE_FRAMEWORK_LIBS})
endif()
