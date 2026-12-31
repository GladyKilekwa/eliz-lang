# Eliz for VS Code

Language support for Eliz, a programming language in development, and its `.elz` files. The extension follows the language as it changes.

## Features

- **The compiler's errors and warnings as you type**, from `eliz lsp`, the language server built into the compiler. Each one has the same name and words as in the terminal, with its `why:` and `try:`; a `fix:` is a quick fix (Cmd/Ctrl+.), and a name that's never used is faded. This needs `eliz` on the `PATH`, or the `eliz.compilerPath` setting.
- **Formatting**: Format Document (Shift+Alt+F) puts the file in Eliz's one style, as `eliz fmt` does: 4-space indents, one space around operators, at most one blank line in a row. Only whitespace changes, and line breaks stay where you put them. Turn on `editor.formatOnSave` to do it on every save. Also from `eliz lsp`.
- **Imports added for you**: completion offers the `pub` names of modules the file doesn't import yet, from the library and from the `.elz` files next to it (typing `circ` offers `geometry::circle_area`), and picking one adds the `import`. Using `string::join` or `join` before importing it gets a quick fix that does the same. Also from `eliz lsp`.
- **Syntax highlighting** that works with any color theme: keywords, types (`@i32`, `@*u8`, `@[4]i32`, `@Pair<i32, f64>`, tuples), functions and methods, `extend` and `interface` blocks, qualified names (`io::println`), parameters and fields, f-strings with the code in `{ }` highlighted, `%s` placeholders, escapes, runes, numbers, attributes (`#(entry)`).
- **Autocomplete**
  - functions, variables, structs and aliases from the file, the prelude's `print`, `println`, `eprint` and `eprintln`, and the names of imported modules
  - after `@`: built-in types, structs, interfaces and aliases
  - after `value.`: the fields and methods of the value's type, inferred from its declaration (`var p = Point::origin()` makes `p.` list `Point`'s fields and methods)
  - after `Type::` or `module::`: the type's functions, or the module's `pub` declarations (`io::println`)
  - inside `import "…"`: the library modules (`esl/io`, `esl/string`), or after `./` or `../` the files next to this one
- **Hover** shows a declaration and the `//` comments above it.
- **Parameter hints** while typing a call's arguments.
- **Go to definition** (F12, or Cmd/Ctrl+click), also into imported files. Import paths are links.
- **Outline**, breadcrumbs and Go to Symbol (Cmd/Ctrl+Shift+O), with fields under their struct and methods under their `extend` block or interface.
- **Snippets**: `main`, `funct`, `struct`, `extend`, `implement`, `interface`, `if`, `ifelse`, `while`, `defer`, `var`, `const`, `global`, `import`, `println`, and more.
- **Warnings** for imports that cannot be found, when the compiler isn't there to report them.

## Imports and the prelude

Imports are found the way the compiler finds them. A path starting with `./` or `../`, such as `import "./geometry"`, is next to the importing file. Any other path, such as `import "esl/io"`, is looked up in the library folders, in order:

1. a `lib` folder holding `esl/`, next to the file or in any folder above it (the compiler's own `lib/`, when you work in its repository),
2. the `lib` folder next to the `eliz` executable on your `PATH`,
3. the folders in the `eliz.importPaths` setting.

A module is named by its `module` line (`module io`), not by its file name, and that name is what goes in front of `::`: `import "esl/io"` gives `io::println`, `import "esl/io" as out` gives `out::println`.

`lib/esl/prelude.elz` is visible in every file without an import, so `print`, `println`, `eprint` and `eprintln` work as they are. A file that starts with `#(no_prelude)`, or one in a package whose `eliz.toml` says `prelude = false`, goes without it.

## Settings

| Setting | Default | |
| --- | --- | --- |
| `eliz.compilerPath` | `""` | The `eliz` to run as the language server, relative to the workspace folder. Empty means the one on the `PATH`. |
| `eliz.importPaths` | `[]` | Extra library folders to search for imports, relative to the workspace folder. |
| `eliz.diagnostics.unresolvedImports` | `true` | Warn when an import cannot be found, when the compiler isn't found. |

**Eliz: Restart Language Server** in the command palette starts `eliz lsp` again, after rebuilding the compiler for example.

## Developing

```sh
npm install
npm run watch     # compile on every change
```

Press F5 in VS Code with this folder open to try the extension in a new window. `npm run package` builds `eliz.vsix`; install it with `code --install-extension eliz.vsix`.

To release: raise `version` in `package.json`, add a line to `CHANGELOG.md`, run `npm run release`, then upload `eliz-release.vsix` on the publisher page (marketplace.visualstudio.com/manage, `…` next to the extension → Update). `npm run publish` does the same from the command line once `vsce login` works; `npm run publish:openvsx` publishes to Open VSX (Cursor, VSCodium).

| Path | |
| --- | --- |
| `src/server.ts` | Finds the compiler and starts `eliz lsp`, the language server. |
| `src/language.ts` | Keywords, built-in types and attributes. Update it when the language changes. |
| `src/parser.ts` | Finds declarations in a file (not the compiler's parser; tolerant of half-typed code). |
| `src/workspace.ts` | Reads, caches and resolves imported files; finds the library folders and the prelude. |
| `src/resolve.ts` | Name lookup and type inference. |
| `src/features/` | Completion, hover, definition, outline, parameter hints, diagnostics. |
| `language/` | The highlighting grammar, editor behavior (brackets, comments, indentation) and snippets. |
