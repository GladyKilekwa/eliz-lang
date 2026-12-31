#!/usr/bin/env bash
# Builds the Eliz compiler on macOS, Linux and Windows (from an MSYS2 CLANG64 shell).
#
#   ./build.sh                 debug build            -> build/debug/eliz
#   ./build.sh release         optimized build        -> build/release/eliz
#   ./build.sh run FILE [ARGS] build, then compile FILE and run it
#   ./build.sh test            build, then run the tests and examples
#   ./build.sh clean           delete build/
#   ./build.sh setup           install LLVM, CMake and Ninja for this platform
set -euo pipefail
cd "$(dirname "$0")"

LLVM_VERSION=23

platform() {
    case "$(uname -s)" in
        Darwin) echo macos ;;
        Linux) echo linux ;;
        MINGW* | MSYS* | CYGWIN*) echo windows ;;
        *) echo unknown ;;
    esac
}

setup() {
    case "$(platform)" in
        macos)
            brew install llvm cmake ninja ccache
            ;;
        linux)
            if command -v apt-get >/dev/null; then
                # LLVM's own packages (apt.llvm.org); distribution packages are often older.
                curl -fsSL https://apt.llvm.org/llvm.sh -o /tmp/llvm.sh
                sudo bash /tmp/llvm.sh "$LLVM_VERSION"
                sudo apt-get install -y "llvm-$LLVM_VERSION-dev" "libpolly-$LLVM_VERSION-dev" cmake ninja-build ccache zlib1g-dev libzstd-dev
            elif command -v pacman >/dev/null; then
                sudo pacman -S --needed llvm clang cmake ninja ccache
            elif command -v dnf >/dev/null; then
                sudo dnf install -y llvm-devel clang cmake ninja-build ccache
            else
                echo "Install LLVM $LLVM_VERSION (with its development files), clang, CMake and Ninja with your package manager." >&2
                exit 1
            fi
            ;;
        windows)
            if [ "${MSYSTEM:-}" != CLANG64 ]; then
                echo "Open the \"MSYS2 CLANG64\" shell and run this again." >&2
                exit 1
            fi
            pacman -S --needed mingw-w64-clang-x86_64-{clang,llvm,lld,cmake,ninja,ccache}
            ;;
        *)
            echo "Unknown platform: $(uname -s)" >&2
            exit 1
            ;;
    esac
}

build() {
    local preset=$1
    if [ "$(platform)" = windows ] && [ "${MSYSTEM:-}" != CLANG64 ]; then
        echo "Warning: not in an MSYS2 CLANG64 shell; LLVM may not be found." >&2
    fi
    # On Linux, prefer the clang that matches LLVM when there is one.
    if [ "$(platform)" = linux ] && [ -z "${CXX:-}" ] && command -v "clang++-$LLVM_VERSION" >/dev/null; then
        export CXX="clang++-$LLVM_VERSION"
    fi
    cmake --preset "$preset" >/dev/null
    cmake --build --preset "$preset"
}

exe() {
    local suffix=""
    [ "$(platform)" = windows ] && suffix=.exe
    echo "build/$1/eliz$suffix"
}

case "${1:-debug}" in
    debug | release)
        build "${1:-debug}"
        echo "Built $(exe "${1:-debug}")"
        ;;
    run)
        shift
        [ $# -ge 1 ] || { echo "usage: ./build.sh run FILE [ARGS...]" >&2; exit 1; }
        build debug
        "$(exe debug)" run "$@"
        ;;
    test)
        build debug
        ctest --preset debug
        ;;
    clean)
        rm -rf build
        ;;
    setup)
        setup
        ;;
    -h | --help | help)
        sed -n '2,9p' "$0" | sed 's/^# \{0,1\}//'
        ;;
    *)
        echo "Unknown command: $1 (try ./build.sh help)" >&2
        exit 1
        ;;
esac
