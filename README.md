# Eliz

Eliz is a compiled, statically typed programming language. It aims for the safety of Rust with the
flexibility of Go and TypeScript: memory is managed with ownership instead of a garbage collector, errors
are values, and the compiler tells you how to fix what it rejects.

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

- Website: [eliz-lang.org](https://eliz-lang.org)
- Language tour: [docs/tour.md](docs/tour.md), or [on the website](https://eliz-lang.org/tour/)
- VS Code extension: [editors/vscode](editors/vscode). Other editors can use `eliz lsp`.

Eliz is in development and has no release yet, so for now you build it from source (below). Bug reports and
ideas are welcome as issues, or by email at hello@eliz-lang.org.

The compiler is written in C++23 on top of LLVM 23.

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

## Releasing

`./release.sh 0.3.0` sets the version of the compiler and the VS Code extension, commits and tags it, and
pushes the tag. That starts the [release workflow](.github/workflows/release.yml), which builds and tests
`eliz` on macOS, Linux and Windows and puts the downloads and the `.vsix` on GitHub Releases. It also
publishes the extension to Open VSX and the VS Code Marketplace when the `OVSX_PAT` and `VSCE_PAT` secrets
are set.

## Licence

Eliz is available under either the [Apache License 2.0](LICENSE-APACHE) or the [MIT licence](LICENSE-MIT), at your choice.
