# Eliz

Eliz is a compiled programming language with the safety of Rust and the flexibility of Go and TypeScript.
Every value has one owner and there's no garbage collector, but the code stays short, and when something's
wrong the compiler says what, why, and how to fix it.

```eliz
struct NotADigit { found @rune }

funct digit(r @rune) @i32 fails NotADigit {
    if !r.is_digit() { fail @NotADigit { found: r } }
    return @i32(r) - @i32('0')
}

funct main() {
    const n = digit('x') else as e {
        println(f"'{e.found}' isn't a digit")
        return
    }
    println(f"{n * 2}")
}
```

- **Website:** [eliz-lang.org](https://eliz-lang.org)
- **Tour of the language:** [eliz-lang.org/tour](https://eliz-lang.org/tour/), also in [docs/tour.md](docs/tour.md)
- **Editor support:** the VS Code extension in [editors/vscode](editors/vscode), and `eliz lsp` for any editor
  that speaks the language server protocol

Eliz is in development and there's no release yet. To try it today, build the compiler from source as below.
Questions, ideas and bug reports are welcome in the issues, or at hello@eliz-lang.org.

The compiler is written in C++23 and builds with LLVM 23.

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
- `lib/`: the standard library, written in Eliz.
- `site/`: the website, built with Astro. `npm run deploy` there publishes it.
- `editors/vscode/`: the VS Code extension.
- `legacy/`: the original compiler, kept for reference; its history is in git.

## Licence

Eliz is available under either the [Apache License 2.0](LICENSE-APACHE) or the [MIT licence](LICENSE-MIT), at your choice.
