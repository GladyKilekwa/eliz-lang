# Eliz

Eliz is a programming language. The compiler is written in C++23 with LLVM 23.

[docs/tour.md](docs/tour.md) shows the whole language through short examples.

## Building

| Platform | Once | Then |
| --- | --- | --- |
| macOS | `./build.sh setup` (Homebrew: llvm, cmake, ninja) | `./build.sh` |
| Linux | `./build.sh setup` (apt.llvm.org on Debian/Ubuntu; pacman, dnf) | `./build.sh` |
| Windows | Install [MSYS2](https://www.msys2.org), open **MSYS2 CLANG64**, `./build.sh setup` | `./build.sh` |

```sh
./build.sh                    # debug build -> build/debug/eliz
./build.sh release            # optimized   -> build/release/eliz
./build.sh run FILE [ARGS]    # build, then: eliz run FILE ARGS
./build.sh test               # every tests/**/*.elz: `eliz run` on it must exit with 0
./build.sh clean
```

`build.sh` only wraps CMake (`cmake --preset debug && cmake --build --preset debug`); VS Code's CMake Tools uses the same presets. Every `.cpp` file under `src/` is built automatically.

## Editor

The **clangd** extension gives C++ completion and errors, from `build/debug/compile_commands.json` (written by the first build). `.clang-format` holds the code style. **CodeLLDB** debugs the compiler (Run and Debug → "Debug eliz").

## Other folders

- `docs/`: the language tour; `ctest` builds every example in it.
- `editors/vscode/`: the VS Code extension.
- `legacy/`: the original compiler, kept for reference; its history is in git.

## Licence

Eliz is available under either the [Apache License 2.0](LICENSE-APACHE) or the [MIT licence](LICENSE-MIT), at your choice.
