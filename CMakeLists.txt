cmake_minimum_required(VERSION 3.21)

# On macOS, build with Apple's clang++: Homebrew's LLVM is built against the system C++
# library, and an older Homebrew clang first on PATH would otherwise be picked.
if(APPLE AND NOT CMAKE_CXX_COMPILER AND NOT DEFINED ENV{CXX} AND EXISTS /usr/bin/clang++)
    set(CMAKE_CXX_COMPILER /usr/bin/clang++)
endif()

project(eliz VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# ---- LLVM -----------------------------------------------------------------------------
# Found through LLVM_DIR when given, else in the usual install places:
#   macOS   Homebrew (brew install llvm)
#   Linux   /usr/lib/llvm-<version> (apt.llvm.org) or the system LLVM
#   Windows MSYS2 CLANG64 (pacman -S mingw-w64-clang-x86_64-llvm)
set(ELIZ_LLVM_VERSION 23 CACHE STRING "LLVM major version to build against")

set(_llvm_hints "/usr/lib/llvm-${ELIZ_LLVM_VERSION}/lib/cmake/llvm" "/usr/lib/llvm/${ELIZ_LLVM_VERSION}/lib/cmake/llvm")
if(APPLE)
    find_program(BREW brew)
    if(BREW)
        foreach(_formula "llvm@${ELIZ_LLVM_VERSION}" llvm)
            execute_process(COMMAND ${BREW} --prefix ${_formula} OUTPUT_VARIABLE _prefix OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
            if(_prefix)
                list(APPEND _llvm_hints "${_prefix}/lib/cmake/llvm")
            endif()
        endforeach()
    endif()
endif()

# (LLVM's package only accepts an exact major.minor request, so check the major version here.)
find_package(LLVM CONFIG REQUIRED HINTS ${_llvm_hints})
if(NOT LLVM_VERSION_MAJOR EQUAL ELIZ_LLVM_VERSION)
    message(FATAL_ERROR "Found LLVM ${LLVM_PACKAGE_VERSION} at ${LLVM_DIR}, but LLVM ${ELIZ_LLVM_VERSION} is needed. "
        "Install it (./build.sh setup), or pass -DLLVM_DIR=<llvm>/lib/cmake/llvm.")
endif()
message(STATUS "Using LLVM ${LLVM_PACKAGE_VERSION} from ${LLVM_DIR}")

# ---- The compiler ---------------------------------------------------------------------
file(GLOB_RECURSE ELIZ_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)
add_executable(eliz ${ELIZ_SOURCES})

target_include_directories(eliz PRIVATE src)
target_include_directories(eliz SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
separate_arguments(_llvm_definitions NATIVE_COMMAND ${LLVM_DEFINITIONS})
target_compile_definitions(eliz PRIVATE
    ${_llvm_definitions}
    ELIZ_VERSION="${PROJECT_VERSION}"
    ELIZ_LLVM_BIN_DIR="${LLVM_TOOLS_BINARY_DIR}"
)

if(LLVM_LINK_LLVM_DYLIB)
    target_link_libraries(eliz PRIVATE LLVM)
else()
    llvm_map_components_to_libnames(_llvm_libs core support passes target targetparser mc native)
    target_link_libraries(eliz PRIVATE ${_llvm_libs})
endif()

if(NOT LLVM_ENABLE_RTTI)
    target_compile_options(eliz PRIVATE $<IF:$<CXX_COMPILER_ID:MSVC>,/GR-,-fno-rtti>)
endif()

if(MSVC)
    target_compile_options(eliz PRIVATE /W4 /permissive-)
else()
    target_compile_options(eliz PRIVATE -Wall -Wextra -Wpedantic -Wno-unused-parameter)
endif()

# Put the LLVM DLLs next to eliz.exe on Windows, so it also runs outside the MSYS2 shell.
if(WIN32)
    add_custom_command(TARGET eliz POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:eliz> $<TARGET_FILE_DIR:eliz>
        COMMAND_EXPAND_LISTS)
endif()

# ---- Tests: every tests/**/*.elz must compile, run and exit with 0 ----------------------
enable_testing()
file(GLOB_RECURSE ELIZ_TESTS CONFIGURE_DEPENDS tests/*.elz)
foreach(_test ${ELIZ_TESTS})
    file(RELATIVE_PATH _name ${CMAKE_SOURCE_DIR}/tests ${_test})
    add_test(NAME ${_name} COMMAND eliz run ${_test})
endforeach()
