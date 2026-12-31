# Runs one test. Called by ctest as:
#   cmake -DELIZ=<compiler> -DKIND=run|diagnostics -DTEST=<file.elz> -P check.cmake
#
# run:          `eliz run` must succeed; if <name>.out exists, the output must match it.
# diagnostics:  `eliz build` is run and its messages must match <name>.err.
# stops:        it must build, then exit with 1, and what it says on the error output must match <name>.err.
#
# With ELIZ_UPDATE=1 in the environment, the expected files are rewritten instead.

cmake_minimum_required(VERSION 3.21) # for today's rules, such as while(TRUE)

get_filename_component(folder ${TEST} DIRECTORY)
get_filename_component(name ${TEST} NAME_WE)
get_filename_component(file ${TEST} NAME)

if(KIND STREQUAL "run")
    set(expected_file ${folder}/${name}.out)
    execute_process(COMMAND ${ELIZ} run ${file}
        WORKING_DIRECTORY ${folder}
        OUTPUT_VARIABLE actual ERROR_VARIABLE messages RESULT_VARIABLE result)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "exited with ${result}\n${messages}${actual}")
    endif()
    if(NOT EXISTS ${expected_file} AND NOT DEFINED ENV{ELIZ_UPDATE})
        return()
    endif()
elseif(KIND STREQUAL "stops")
    set(expected_file ${folder}/${name}.err)
    set(output ${CMAKE_CURRENT_BINARY_DIR}/${name}.stops-test)
    execute_process(COMMAND ${ELIZ} build ${file} -o ${output}
        WORKING_DIRECTORY ${folder}
        OUTPUT_QUIET ERROR_VARIABLE messages RESULT_VARIABLE result)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "didn't build\n${messages}")
    endif()
    execute_process(COMMAND ${output}
        WORKING_DIRECTORY ${folder}
        OUTPUT_QUIET ERROR_VARIABLE actual RESULT_VARIABLE result)
    file(REMOVE ${output})
    if(NOT result EQUAL 1)
        message(FATAL_ERROR "exited with ${result}, not 1\n${actual}")
    endif()
else()
    set(expected_file ${folder}/${name}.err)
    set(output ${CMAKE_CURRENT_BINARY_DIR}/${name}.diagnostics-test)
    # Working from the test's folder keeps the paths in the messages short and the same everywhere.
    execute_process(COMMAND ${ELIZ} build ${file} -o ${output}
        WORKING_DIRECTORY ${folder}
        OUTPUT_QUIET ERROR_VARIABLE actual)
    file(REMOVE ${output})
endif()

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
    message(FATAL_ERROR "output differs from ${expected_file}")
endif()
