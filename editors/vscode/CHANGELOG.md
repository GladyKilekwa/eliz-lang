# Changelog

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
