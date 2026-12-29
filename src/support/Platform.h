#pragma once

// The platform eliz itself is built for. Every macro is defined as 1 or 0: test with #if, not #ifdef.

#include <bit>
#include <string_view>

#define ELIZ_OS_WINDOWS 0
#define ELIZ_OS_MACOS 0
#define ELIZ_OS_IOS 0
#define ELIZ_OS_LINUX 0
#define ELIZ_OS_ANDROID 0
#define ELIZ_OS_FREEBSD 0
#define ELIZ_OS_OPENBSD 0
#define ELIZ_OS_NETBSD 0

#if defined(_WIN32)
    #undef ELIZ_OS_WINDOWS
    #define ELIZ_OS_WINDOWS 1
#elif defined(__APPLE__) && defined(__MACH__)
    #include <TargetConditionals.h>
    #if TARGET_OS_IPHONE
        #undef ELIZ_OS_IOS
        #define ELIZ_OS_IOS 1
    #else
        #undef ELIZ_OS_MACOS
        #define ELIZ_OS_MACOS 1
    #endif
#elif defined(__ANDROID__) // before __linux__: Android defines both
    #undef ELIZ_OS_ANDROID
    #define ELIZ_OS_ANDROID 1
#elif defined(__linux__)
    #undef ELIZ_OS_LINUX
    #define ELIZ_OS_LINUX 1
#elif defined(__FreeBSD__)
    #undef ELIZ_OS_FREEBSD
    #define ELIZ_OS_FREEBSD 1
#elif defined(__OpenBSD__)
    #undef ELIZ_OS_OPENBSD
    #define ELIZ_OS_OPENBSD 1
#elif defined(__NetBSD__)
    #undef ELIZ_OS_NETBSD
    #define ELIZ_OS_NETBSD 1
#else
    #error "eliz: unknown operating system, add it to src/support/Platform.h"
#endif

#define ELIZ_OS_APPLE (ELIZ_OS_MACOS || ELIZ_OS_IOS)
#define ELIZ_OS_BSD (ELIZ_OS_FREEBSD || ELIZ_OS_OPENBSD || ELIZ_OS_NETBSD)
#define ELIZ_OS_POSIX (ELIZ_OS_APPLE || ELIZ_OS_LINUX || ELIZ_OS_ANDROID || ELIZ_OS_BSD)

#if defined(__MINGW32__)
    #define ELIZ_ENV_MINGW 1
#else
    #define ELIZ_ENV_MINGW 0
#endif

#define ELIZ_ARCH_X86_64 0
#define ELIZ_ARCH_X86 0
#define ELIZ_ARCH_ARM64 0
#define ELIZ_ARCH_ARM 0
#define ELIZ_ARCH_RISCV64 0
#define ELIZ_ARCH_WASM 0

#if defined(__aarch64__) || defined(_M_ARM64) || defined(_M_ARM64EC) // before x86_64: ARM64EC also defines _M_X64
    #undef ELIZ_ARCH_ARM64
    #define ELIZ_ARCH_ARM64 1
#elif defined(__x86_64__) || defined(_M_X64) || defined(_M_AMD64)
    #undef ELIZ_ARCH_X86_64
    #define ELIZ_ARCH_X86_64 1
#elif defined(__i386__) || defined(_M_IX86)
    #undef ELIZ_ARCH_X86
    #define ELIZ_ARCH_X86 1
#elif defined(__arm__) || defined(_M_ARM)
    #undef ELIZ_ARCH_ARM
    #define ELIZ_ARCH_ARM 1
#elif defined(__riscv) && __riscv_xlen == 64
    #undef ELIZ_ARCH_RISCV64
    #define ELIZ_ARCH_RISCV64 1
#elif defined(__wasm__)
    #undef ELIZ_ARCH_WASM
    #define ELIZ_ARCH_WASM 1
#else
    #error "eliz: unknown CPU architecture, add it to src/support/Platform.h"
#endif

#define ELIZ_COMPILER_CLANG 0
#define ELIZ_COMPILER_GCC 0
#define ELIZ_COMPILER_MSVC 0

#if defined(__clang__) // first: clang also defines __GNUC__, and clang-cl _MSC_VER
    #undef ELIZ_COMPILER_CLANG
    #define ELIZ_COMPILER_CLANG 1
#elif defined(__GNUC__)
    #undef ELIZ_COMPILER_GCC
    #define ELIZ_COMPILER_GCC 1
#elif defined(_MSC_VER)
    #undef ELIZ_COMPILER_MSVC
    #define ELIZ_COMPILER_MSVC 1
#endif

namespace eliz::platform {
    inline constexpr bool is_windows = ELIZ_OS_WINDOWS;
    inline constexpr bool is_macos = ELIZ_OS_MACOS;
    inline constexpr bool is_linux = ELIZ_OS_LINUX;
    inline constexpr bool is_apple = ELIZ_OS_APPLE;
    inline constexpr bool is_posix = ELIZ_OS_POSIX;

    inline constexpr std::string_view os_name = ELIZ_OS_WINDOWS   ? "windows"
                                                : ELIZ_OS_MACOS   ? "macos"
                                                : ELIZ_OS_IOS     ? "ios"
                                                : ELIZ_OS_ANDROID ? "android"
                                                : ELIZ_OS_LINUX   ? "linux"
                                                : ELIZ_OS_FREEBSD ? "freebsd"
                                                : ELIZ_OS_OPENBSD ? "openbsd"
                                                : ELIZ_OS_NETBSD  ? "netbsd"
                                                                  : "unknown";

    inline constexpr std::string_view arch_name = ELIZ_ARCH_X86_64    ? "x86_64"
                                                  : ELIZ_ARCH_ARM64   ? "arm64"
                                                  : ELIZ_ARCH_X86     ? "x86"
                                                  : ELIZ_ARCH_ARM     ? "arm"
                                                  : ELIZ_ARCH_RISCV64 ? "riscv64"
                                                  : ELIZ_ARCH_WASM    ? "wasm"
                                                                      : "unknown";

    inline constexpr std::string_view compiler_name = ELIZ_COMPILER_CLANG  ? "clang"
                                                      : ELIZ_COMPILER_GCC  ? "gcc"
                                                      : ELIZ_COMPILER_MSVC ? "msvc"
                                                                           : "unknown";

    inline constexpr int pointer_bits = sizeof(void *) * 8;
    inline constexpr bool is_little_endian = std::endian::native == std::endian::little;

    inline constexpr std::string_view executable_suffix = ELIZ_OS_WINDOWS ? ".exe" : "";
    inline constexpr std::string_view object_suffix = ELIZ_OS_WINDOWS && !ELIZ_ENV_MINGW ? ".obj" : ".o";
} // namespace eliz::platform
