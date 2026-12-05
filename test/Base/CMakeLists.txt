file(GLOB BASE_SRC CONFIGURE_DEPENDS "*.cpp" "*.hpp" "*.inl")
zancle_add_test(test-zancle-base SOURCES ${BASE_SRC})

# GCC 16's `<contracts>` needs C++26 (and enables contracts there)
if(ZA_COMPILER_GCC AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 16)
    set_source_files_properties(SourceLocationThenContracts.test.cpp PROPERTIES
        COMPILE_OPTIONS -std=c++26
        SKIP_PRECOMPILE_HEADERS ON)
endif()
