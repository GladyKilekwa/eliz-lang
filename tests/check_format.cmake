# Runs one formatter test: eliz fmt must turn tests/format/<name>.elz into <name>.out, and leave
# <name>.out as it is, since formatted code is already formatted. Called by ctest as:
#   cmake -DELIZ=<compiler> -DTEST=<file.elz> -P check_format.cmake
# With ELIZ_UPDATE=1 in the environment, <name>.out is rewritten instead.

cmake_minimum_required(VERSION 3.21) # for today's rules, such as while(TRUE)

get_filename_component(folder ${TEST} DIRECTORY)
get_filename_component(name ${TEST} NAME_WE)
set(expected_file ${folder}/${name}.out)
set(work ${CMAKE_CURRENT_BINARY_DIR}/${name}.format-test.elz)

function(format_copy source out)
    configure_file(${source} ${work} COPYONLY)
    execute_process(COMMAND ${ELIZ} fmt ${work} OUTPUT_QUIET ERROR_VARIABLE messages RESULT_VARIABLE result)
    if(NOT result EQUAL 0 OR messages)
        message(FATAL_ERROR "eliz fmt failed on ${source}\n${messages}")
    endif()
    file(READ ${work} formatted)
    file(REMOVE ${work})
    set(${out} "${formatted}" PARENT_SCOPE)
endfunction()

format_copy(${TEST} actual)
if(DEFINED ENV{ELIZ_UPDATE})
    file(WRITE ${expected_file} "${actual}")
    message(STATUS "wrote ${expected_file}")
    return()
endif()
if(NOT EXISTS ${expected_file})
    message(FATAL_ERROR "${expected_file} is missing; run with ELIZ_UPDATE=1 to make it")
endif()
file(READ ${expected_file} expected)
if(NOT actual STREQUAL expected)
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/${name}.actual "${actual}")
    execute_process(COMMAND diff -u ${expected_file} ${CMAKE_CURRENT_BINARY_DIR}/${name}.actual)
    message(FATAL_ERROR "eliz fmt gave something other than ${expected_file}")
endif()

format_copy(${expected_file} again)
if(NOT again STREQUAL expected)
    message(FATAL_ERROR "formatting ${expected_file} again changed it")
endif()
