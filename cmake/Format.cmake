# Check executable exists
if(NOT EXISTS ${CLANG_FORMAT_EXECUTABLE})
    find_program(CLANG_FORMAT_EXEC_TEMP ${CLANG_FORMAT_EXECUTABLE})
    if(CLANG_FORMAT_EXEC_TEMP)
        set(CLANG_FORMAT_EXECUTABLE ${CLANG_FORMAT_EXEC_TEMP})
        unset(CLANG_FORMAT_EXEC_TEMP)
    else()
        message(FATAL_ERROR "Unable to find clang-format executable: \"${CLANG_FORMAT_EXECUTABLE}\"")
    endif()
endif()

# Check executable version
execute_process(COMMAND ${CLANG_FORMAT_EXECUTABLE} --version OUTPUT_VARIABLE CLANG_FORMAT_VERSION)
string(REGEX MATCH "clang-format version ([0-9]+)" CLANG_FORMAT_VERSION ${CLANG_FORMAT_VERSION})
unset(CLANG_FORMAT_VERSION)
if(CMAKE_MATCH_1 LESS 17)
    message(FATAL_ERROR "clang-format version ${CMAKE_MATCH_1} not supported. Must use version 17 or newer")
endif()

# Collect the sources (all the `.h` files in these folders are 3rd party code)
set(SOURCES "")
foreach(FOLDER IN ITEMS examples include src test tools)
    file(GLOB_RECURSE folder_files "${FOLDER}/*.hpp" "${FOLDER}/*.inl" "${FOLDER}/*.cpp" "${FOLDER}/*.mm" "${FOLDER}/*.m")
    list(FILTER folder_files EXCLUDE REGEX "AnkerlUnorderedDense.hpp|PrecomputedQuadIndices.inl") # 3rd party and generated code
    list(APPEND SOURCES ${folder_files})
endforeach()

# Run in batches, as a command line with all the files is too long for Windows
list(LENGTH SOURCES source_count)
math(EXPR last_index "${source_count} - 1")
foreach(start RANGE 0 ${last_index} 100)
    list(SUBLIST SOURCES ${start} 100 batch)
    execute_process(COMMAND ${CLANG_FORMAT_EXECUTABLE} -i ${batch} COMMAND_ERROR_IS_FATAL ANY)
endforeach()
