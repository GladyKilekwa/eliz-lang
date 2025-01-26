
/*
    This file contains a bunch of utilities essentials to
    all the compiler different components.
*/

#pragma once

#define DEBUG_MODE

#ifdef DEBUG_MODE
    #define DEBUG std::clog
#else
    #define DEBUG __canceled_output
#endif

/* Platform checking */
#if defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || defined(__NT__) || defined(__CYGWIN__)
    #define __ELIZ_WINDOWS__
#endif

#if defined(unix) || defined(__unix) || defined(__unix__)
    #define __ELIZ_UNIX__
#endif

#if defined(__APPLE__) || defined(__MACH__)
    #define __ELIZ_APPLE__
#endif

#if defined(linux) || defined(__linux__) || defined(__linux)
    #define __ELIZ_LINUX__
#endif

#if defined(__ANDROID__)
    #define __ELIZ_ANDROID__
#endif

#if defined(__FreeBSD__)
    #define __ELIZ_FREEBSD__
#endif

#if defined(_X86_) || defined(i386) || defined(__i386)
    #define __ELIZ_x32__
#endif

#if defined(__x86_64__)
    #define __ELIZ_x64__
#endif


// #ifdef __ELIZ_WINDOWS__
//     #include <windows.h>
// #else
//     #include <experimental/filesystem>
//     namespace fs = std::experimental::filesystem;
// #endif

#include <filesystem>
namespace fs = std::filesystem;

#ifdef __ELIZ_LINUX__
    #include <sys/wait.h>
#endif


#ifndef WEXITSTATUS
    #define WEXITSTATUS(e) (((e) & 0xC0000000) == 0)
#endif

#define TODO std::cerr << "\n\n\nTODO(" << __LINE__ << ")\n\n\n"

#include "basic.hpp" // By Hyco-Corp
#include <limits.h>
#include <string>
#include <sstream>

#ifndef _LLVM_LIB
#define _LLVM_LIB
    /* The LLVM library */
    #include <llvm/IR/IRBuilder.h> 
    #include <llvm/IR/LLVMContext.h> 
    #include <llvm/IR/Module.h> 
    #include <llvm/IR/Verifier.h> 
    #include <llvm/IR/Function.h> 
    #include <llvm/IR/Type.h> 
    #include <llvm/IR/BasicBlock.h> 
    #include <llvm/IR/Instructions.h> 
    #include <llvm/IR/DerivedTypes.h> 
    #include <llvm/IR/Constants.h> 
    #include <llvm/IR/GlobalVariable.h> 
    #include <llvm/IR/PassManager.h> 
    #include <llvm/IR/LegacyPassManager.h> 
    #include <llvm/ADT/STLExtras.h> 
    #include <llvm/ADT/APFloat.h> 
    #include <llvm/MC/TargetRegistry.h> 
    #include <llvm/Support/TargetSelect.h> 
    #include <llvm/Support/raw_ostream.h> 
    #include <llvm/Support/FileSystem.h> 
    #include <llvm/Support/Host.h> 
    #include <llvm/Target/TargetMachine.h> 
    #include <llvm/Target/TargetOptions.h> 
    #include <llvm/Transforms/InstCombine/InstCombine.h> 
    #include <llvm/Transforms/Scalar/GVN.h>
#endif // _LLVM_LIB

/* Globals */
std::stringstream __canceled_output;
const const char* __LOREM_IPSUM =
"Lorem ipsum dolor sit amet consectetur adipisicing elit.\n"
"Ab illo saepe laudantium voluptas doloribus blanditiis fugit soluta provident, distinctio repellat excepturi labore sapiente numquam expedita odio, tempore omnis consequuntur atque?\n"
"Architecto facere ea quam, labore facilis obcaecati corrupti reiciendis vitae nihil necessitatibus, error, id porro eum non.\n"
"Sunt porro cupiditate corrupti ea.\n"
"Harum corrupti nam assumenda molestias aut?\n"
"Dolore mollitia et ratione fuga quas impedit nemo maxime sint nulla corporis quisquam perspiciatis, maiores aliquam!\n"
"Nemo dignissimos ratione impedit.\n"
"Cum quibusdam soluta sequi voluptatem quisquam nesciunt quae debitis inventore harum.\n"
"Aspernatur, possimus expedita cupiditate sequi repellendus ipsam.\n"
"Id, repellat impedit ipsa excepturi perspiciatis sed laudantium, quos cupiditate aliquam placeat velit officiis saepe voluptatibus nam.\n"
"Cumque dicta error autem aut.";

namespace eliz {
    std::map<fs::path, std::string> open_files_content;
    const std::string StatementTerminator = "SEMICOLON";
}