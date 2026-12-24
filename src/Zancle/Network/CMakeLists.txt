set(INCROOT ${PROJECT_SOURCE_DIR}/include/Zancle/Network)
set(SRCROOT ${PROJECT_SOURCE_DIR}/src/Zancle/Network)

file(GLOB SRC CONFIGURE_DEPENDS "${INCROOT}/*.hpp" "${INCROOT}/*.inl"  "${SRCROOT}/*.hpp" "${SRCROOT}/*.inl" "${SRCROOT}/*.cpp")

# add platform specific sources
if(ZA_OS_WINDOWS)
    list(APPEND SRC
        ${SRCROOT}/Win32/SocketImpl.cpp
    )
else()
    list(APPEND SRC
        ${SRCROOT}/Unix/SocketImpl.cpp
    )
endif()

# define the zancle-network target
zancle_add_library(Network
                 SOURCES ${SRC}
                 DEPENDENCIES "Dependencies.cmake.in")

# setup dependencies
target_link_libraries(zancle-network PUBLIC Zancle::System)
if(ZA_OS_WINDOWS)
    target_link_libraries(zancle-network PRIVATE Crypt32 ws2_32)
endif()

# use a block to scope option variables we have to set
block()
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    set(BUILD_SHARED_LIBS OFF)
    set(ENABLE_TESTING OFF)
    set(MBEDTLS_AS_SUBPROJECT OFF)
    set(ENABLE_PROGRAMS OFF)
    set(MBEDTLS_FATAL_WARNINGS OFF)
    set(GEN_FILES OFF)

    set(mbedtls_version 3.6.5)
    set(mbedtls_patch_script ${PROJECT_SOURCE_DIR}/tools/mbedtls/PatchMbedTLS.cmake)

    # The cache contains the patched files, so another script needs another folder
    file(SHA256 ${mbedtls_patch_script} mbedtls_patch_hash)
    string(SUBSTRING ${mbedtls_patch_hash} 0 8 mbedtls_patch_hash)
    set(mbedtls_cache_key ${mbedtls_version}-${mbedtls_patch_hash})

    # A failed download of an archive leaves an empty folder in the cache, which CPM takes for the package next time
    set(mbedtls_cache_dir "${CPM_SOURCE_CACHE}/mbedtls/${mbedtls_cache_key}")
    if(CPM_SOURCE_CACHE AND EXISTS "${mbedtls_cache_dir}" AND NOT EXISTS "${mbedtls_cache_dir}/CMakeLists.txt")
        file(REMOVE_RECURSE "${mbedtls_cache_dir}")
    endif()

    CPMAddPackage(
        NAME mbedtls
        CUSTOM_CACHE_KEY ${mbedtls_cache_key}
        URL https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-${mbedtls_version}/mbedtls-${mbedtls_version}.tar.bz2
        URL_HASH SHA256=4a11f1777bb95bf4ad96721cac945a26e04bf19f57d905f241fe77ebeddf46d8
        DOWNLOAD_NO_PROGRESS ON
        SYSTEM TRUE
        # patch out parts we don't want of the MbedTLS CMake configuration and write to configuration files
        # - disable building 3rdparty targets
        # - add CMAKE_DEBUG_POSTFIX
        # - configure mbedtls_config.h
        # - provide threading_alt.h
        PATCH_COMMAND ${CMAKE_COMMAND} -DMBEDTLS_DIR=. -P ${mbedtls_patch_script}
    )
endblock()

zancle_tame_thirdparty(TARGETS mbedtls mbedcrypto mbedx509)

target_link_libraries(zancle-network PRIVATE mbedtls mbedcrypto mbedx509)

if(ZA_OS_MACOS)
    target_link_libraries(zancle-network PRIVATE "-framework Security" "-framework CoreFoundation")
endif()

# TODO P1: update mbedtls to 4.x
