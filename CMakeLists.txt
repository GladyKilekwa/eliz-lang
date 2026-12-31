cmake_minimum_required(VERSION 3.21)

# On macOS, build with Apple's clang++: Homebrew's LLVM is built against the system C++
# library, and an older Homebrew clang first on PATH would otherwise be picked.
if(APPLE AND NOT CMAKE_CXX_COMPILER AND NOT DEFINED ENV{CXX} AND EXISTS /usr/bin/clang++)
    set(CMAKE_CXX_COMPILER /usr/bin/clang++)
endif()
if(APPLE AND NOT CMAKE_C_COMPILER AND NOT DEFINED ENV{CC} AND EXISTS /usr/bin/clang)
    set(CMAKE_C_COMPILER /usr/bin/clang)
endif()

# C is enabled only because LLVM's CMake package checks for C headers.
project(eliz VERSION 0.1.0 LANGUAGES C CXX)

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

# ---- Libraries ------------------------------------------------------------------------
# Downloaded on the first configure (into build/<preset>/_deps), nothing to install.
# To update one: change the version in the URL and its SHA256 (`shasum -a 256 <file>`).
include(FetchContent)

# toml++: reading and writing TOML files.   #include <toml++/toml.hpp>
FetchContent_Declare(tomlplusplus
    URL https://github.com/marzer/tomlplusplus/archive/refs/tags/v3.5.2.tar.gz
    URL_HASH SHA256=d1fda591467cdf06f61ccf977cafca726c23a383445cbf3c41c1ba2457d6af17
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)

# nlohmann/json: reading and writing JSON.  #include <nlohmann/json.hpp>
FetchContent_Declare(nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)

FetchContent_MakeAvailable(tomlplusplus nlohmann_json)

# ---- The compiler ---------------------------------------------------------------------
file(GLOB_RECURSE ELIZ_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)
add_executable(eliz ${ELIZ_SOURCES})

target_include_directories(eliz PRIVATE src)

# The standard library goes next to the binary, where `import "ESL/IO"` looks for it. Copied on
# every build, so editing only lib/ still updates it.
add_custom_target(eliz_lib ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/lib $<TARGET_FILE_DIR:eliz>/lib)
add_dependencies(eliz eliz_lib)
target_include_directories(eliz SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
separate_arguments(_llvm_definitions NATIVE_COMMAND ${LLVM_DEFINITIONS})
target_compile_definitions(eliz PRIVATE
    ${_llvm_definitions}
    ELIZ_VERSION="${PROJECT_VERSION}"
    ELIZ_LLVM_BIN_DIR="${LLVM_TOOLS_BINARY_DIR}"
)

target_link_libraries(eliz PRIVATE tomlplusplus::tomlplusplus nlohmann_json::nlohmann_json)

# The release builds link LLVM in statically, so eliz runs without LLVM installed.
option(ELIZ_STATIC_LLVM "Link LLVM's static libraries instead of its shared library" OFF)
if(LLVM_LINK_LLVM_DYLIB AND NOT ELIZ_STATIC_LLVM)
    target_link_libraries(eliz PRIVATE LLVM)
else()
    llvm_map_components_to_libnames(_llvm_libs core support passes target targetparser mc native)
    target_link_libraries(eliz PRIVATE ${_llvm_libs})
    # LLVM's static libraries ask for libraries eliz never calls into (z3); leave those out, and
    # take zstd's static library where there is one, as it isn't part of macOS
    if(TARGET zstd::libzstd_shared AND zstd_STATIC_LIBRARY)
        set_target_properties(zstd::libzstd_shared PROPERTIES IMPORTED_LOCATION ${zstd_STATIC_LIBRARY})
    endif()
    if(APPLE)
        target_link_options(eliz PRIVATE -Wl,-dead_strip -Wl,-dead_strip_dylibs)
    elseif(UNIX)
        target_link_options(eliz PRIVATE -Wl,--gc-sections -Wl,--as-needed -static-libstdc++ -static-libgcc)
    endif()
endif()

if(NOT LLVM_ENABLE_RTTI)
    target_compile_options(eliz PRIVATE $<IF:$<CXX_COMPILER_ID:MSVC>,/GR-,-fno-rtti>)
endif()

# ---- Faster builds --------------------------------------------------------------------
# Precompiled header: LLVM's headers are large and slow to parse. They are parsed once
# into a precompiled header, which every .cpp file then loads instead. Add headers that
# many files include; remove ones that become rare.
option(ELIZ_PCH "Precompile the common LLVM and standard headers" ON)
if(ELIZ_PCH)
    target_precompile_headers(eliz PRIVATE
        <llvm/IR/IRBuilder.h>
        <llvm/IR/LLVMContext.h>
        <llvm/IR/Module.h>
        <llvm/IR/Verifier.h>
        <llvm/ADT/SmallVector.h>
        <llvm/ADT/StringRef.h>
        <llvm/Support/raw_ostream.h>
        <memory>
        <optional>
        <string>
        <string_view>
        <unordered_map>
        <variant>
        <vector>
    )
endif()

# ccache: when a file and its flags have not changed, reuse the earlier result, even after
# ./build.sh clean or in another build folder. Used when installed.
option(ELIZ_CCACHE "Use ccache when it is installed" ON)
if(ELIZ_CCACHE)
    find_program(CCACHE ccache)
endif()
if(ELIZ_CCACHE AND CCACHE)
    # The settings let ccache work together with the precompiled header.
    set_target_properties(eliz PROPERTIES CXX_COMPILER_LAUNCHER
        "${CCACHE};sloppiness=pch_defines,time_macros,include_file_mtime,include_file_ctime")
    if(ELIZ_PCH AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(eliz PRIVATE -Xclang -fno-pch-timestamp)
    endif()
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

# ---- Tests ----------------------------------------------------------------------------
# tests/run/*.elz must run and exit with 0, printing <name>.out when there is one.
# tests/diagnostics/*.elz must give exactly the messages in <name>.err.
# tests/stops/*.elz must build, then stop with exit code 1 and the error output in <name>.err.
# examples/*.elz with a main must run and exit with 0.
# site/src/examples/*.elz must run and print <name>.out, which the website shows.
# docs/*.md: each ```eliz example must build cleanly.
# tests/lsp/*.elz: opened in eliz lsp, what it publishes must match <name>.out.
# tests/format/*.elz: eliz fmt must turn it into <name>.out.
# Files in their subfolders are helpers to import, not tests.
# ELIZ_UPDATE=1 ctest --preset debug rewrites the expected files.
enable_testing()
foreach(_kind run diagnostics stops)
    file(GLOB _tests CONFIGURE_DEPENDS tests/${_kind}/*.elz)
    foreach(_test ${_tests})
        get_filename_component(_name ${_test} NAME_WE)
        add_test(NAME ${_kind}/${_name}
            COMMAND ${CMAKE_COMMAND} -DELIZ=$<TARGET_FILE:eliz> -DKIND=${_kind} -DTEST=${_test}
                -P ${CMAKE_SOURCE_DIR}/tests/check.cmake)
    endforeach()
endforeach()

# docs/*.md: every ```eliz example must build without errors or warnings
file(GLOB _docs CONFIGURE_DEPENDS docs/*.md)
foreach(_doc ${_docs})
    get_filename_component(_name ${_doc} NAME_WE)
    set(_out ${CMAKE_BINARY_DIR}/docs/${_name})
    file(MAKE_DIRECTORY ${_out})
    add_test(NAME docs/${_name}
        COMMAND ${CMAKE_COMMAND} -DELIZ=$<TARGET_FILE:eliz> -DDOC=${_doc} -DOUT=${_out}
            -P ${CMAKE_SOURCE_DIR}/tests/check_docs.cmake)
endforeach()

# tests/lsp/*.elz: what eliz lsp publishes for the file must match <name>.out
file(GLOB _lsp_tests CONFIGURE_DEPENDS tests/lsp/*.elz)
foreach(_test ${_lsp_tests})
    get_filename_component(_name ${_test} NAME_WE)
    add_test(NAME lsp/${_name}
        COMMAND ${CMAKE_COMMAND} -DELIZ=$<TARGET_FILE:eliz> -DTEST=${_test} -P ${CMAKE_SOURCE_DIR}/tests/check_lsp.cmake)
endforeach()

# tests/format/*.elz: eliz fmt must give <name>.out, and leave that as it is. The library and the
# run tests must already be formatted.
file(GLOB _format_tests CONFIGURE_DEPENDS tests/format/*.elz)
foreach(_test ${_format_tests})
    get_filename_component(_name ${_test} NAME_WE)
    add_test(NAME format/${_name}
        COMMAND ${CMAKE_COMMAND} -DELIZ=$<TARGET_FILE:eliz> -DTEST=${_test} -P ${CMAKE_SOURCE_DIR}/tests/check_format.cmake)
endforeach()
add_test(NAME format/already_formatted COMMAND eliz fmt --check lib tests/run WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

file(GLOB _examples CONFIGURE_DEPENDS examples/*.elz)
foreach(_example ${_examples})
    file(STRINGS ${_example} _main REGEX "funct main\\(")
    if(_main)
        get_filename_component(_name ${_example} NAME_WE)
        add_test(NAME examples/${_name}
            COMMAND ${CMAKE_COMMAND} -DELIZ=$<TARGET_FILE:eliz> -DKIND=run -DTEST=${_example}
                -P ${CMAKE_SOURCE_DIR}/tests/check.cmake)
    endif()
endforeach()

file(GLOB _site_examples CONFIGURE_DEPENDS site/src/examples/*.elz)
foreach(_example ${_site_examples})
    get_filename_component(_name ${_example} NAME_WE)
    add_test(NAME site/${_name}
        COMMAND ${CMAKE_COMMAND} -DELIZ=$<TARGET_FILE:eliz> -DKIND=run -DTEST=${_example}
            -P ${CMAKE_SOURCE_DIR}/tests/check.cmake)
endforeach()
