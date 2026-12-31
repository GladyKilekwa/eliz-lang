# Changelog

## Unreleased

Follows the rewrite's new module rules, and shows the compiler's own errors.

- The compiler's errors and warnings show as you type, from `eliz lsp`, with the same names and words as in the terminal. A `fix:` is a quick fix, and a name that's never used is faded. The extension finds `eliz` on the `PATH`, or in the new `eliz.compilerPath` setting; without it, only missing imports are warned about, as before.
- **Eliz: Restart Language Server**, for after the compiler is rebuilt.
- Highlighting for `for`, `in`, `switch`, `case`, `enum`, `is`, and `fails`, `fail` and `try`, which had no colour. The type after `is`, `fails` and `case` is coloured as a type, and so is a scoped one such as `fs::FileError` wherever it's written; `Point::origin()` colours `Point` as a type, and `io::` stays a module.
- Format Document, and format on save, through `eliz fmt`'s formatter. Eliz is the default formatter for `.elz` files.
- Imports are added for you: completion offers names from modules that aren't imported yet, in the library or next to the file, and adds the `import` when one is picked. A name or module used before it's imported gets a quick fix that imports it.

- The standard library is `esl/io` and `esl/string`, in the compiler's `lib/` folder: `import "esl/io"` gives `io::println`. Snippets, completion and examples use the new names; `ESL/IO` and `IO::` are gone.
- Imports are found like the compiler finds them: `./` and `../` paths next to the file, any other in the library folders (a `lib` folder above the file, the one next to `eliz` on the `PATH`, then `eliz.importPaths`). The `import` folder is no longer searched.
- A module's name comes from its `module` line, never from its file name. `module` snippets give a lowercase name.
- The prelude: `print`, `println`, `eprint` and `eprintln` complete, hover and show parameter hints with no import, and go to definition jumps to the function in `esl/io`. `#(no_prelude)` at the start of a file, or `prelude = false` in `eliz.toml`, turns it off.
- The `println` snippet writes a plain `println(...)`.
- Completion offers the names of imported modules, and after `module::` only its `pub` declarations.
- Typing `import "./` lists the files next to the current one.
- f-strings: `f"sum is {a + b:.2}"`. The code in `{ }` is highlighted as code, and hover, go to definition and completion work there; `:.2` and `{{ }}` have their own colours. `{x}` in a plain string is no longer coloured as a placeholder, since only f-strings fill values in.

## 0.2.0

Follows the rewrite's new syntax.

- Return types come after the parameters: `funct add(a @i32, b @i32) @i32`, `funct<T: Shape> max(a @T, b @T) @T`. One-line bodies use `= expression`; `: statement` bodies are gone.
- Methods live in `extend Point { ... }` and `extend Circle: Shape { ... }` blocks, with an untyped `self` or `&self`. The outline shows each block with its methods; hover shows a method inside its block.
- New keywords `extend`, `interface`, `pub` and `as`. `global` is back for mutable globals.
- Variables put the type after the name: `var x @i32 = 5`, `global count @i32 = 0`, `const PI @f64 = 3.14`.
- `alias new = old` for types and names: `alias int = @i32`, `alias print = IO::println`. Calls through an alias get parameter hints.
- `import "ESL/IO" as io`; imported names are qualified (`IO::println`, `io::println`), with completion, hover and parameter hints. The bare `import ESL::IO` form is gone.
- Attributes are `#(...)` only: `#(entry)`, `#(no_prelude)`.
- Typed variadics `nums ...@i32`; a bare `...` is for body-less C declarations.
- Types: `u8` to `u64`, `f32`, `f64`, `rune`, `str`, arrays and slices (`@[4]i32`, `@[]i32`), generics (`@Pair<i32, f64>`, `max!<i64>(...)`), qualified names (`@Geometry::Vec2`) and tuples (`@(i32, i32)`). `void`, `i1`, `float` and `double` are gone.
- Removed the reserved words `for`, `do`, `switch`, `case`, `type`, `public`, `private` and `local`, which the language no longer has. Removed the `->`, `++` and `--` operators.
- `0d` decimal numbers, and `//` section dividers (`// ---- Types ----`) are no longer taken as documentation.
- Only `.elz` files are Eliz files; `.eliz` and `.melz` are no longer recognized.

## 0.1.0

- Rewrote syntax highlighting with standard scopes, so every color theme colors Eliz fully. Fixed struct and module names, numbers, block comments and string placeholders.
- Added autocomplete, hover, parameter hints, go to definition, clickable imports, outline and warnings for missing imports.
- Added snippets.
- Added the Eliz icon for the extension and for Eliz files.
- Better editing: indentation, comment toggling, folding regions, auto-closing quotes only outside strings.

## 0.0.5 and earlier

- Syntax highlighting only.
