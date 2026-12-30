# Eliz for VS Code

Language support for Eliz, a programming language in development, and its `.elz` files. The extension follows the language as it changes.

## Features

- **Syntax highlighting** that works with any color theme: keywords, types (`@i32`, `@*u8`, `@[4]i32`, `@Pair<i32, f64>`, tuples), functions and methods, `extend` and `interface` blocks, qualified names (`IO::println`), parameters and fields, strings with `{d}` / `%s` placeholders and escapes, runes, numbers, attributes (`#(entry)`).
- **Autocomplete**
  - functions, variables, structs and aliases from the file and everything it imports
  - after `@`: built-in types, structs, interfaces and aliases
  - after `value.`: the fields and methods of the value's type, inferred from its declaration (`var p = Point::origin()` makes `p.` list `Point`'s fields and methods)
  - after `Type::` or `Module::`: the type's functions, or the module's declarations
  - inside `import "…"`: the files you can import
- **Hover** shows a declaration and the `//` comments above it.
- **Parameter hints** while typing a call's arguments.
- **Go to definition** (F12, or Cmd/Ctrl+click), also into imported files. Import paths are links.
- **Outline**, breadcrumbs and Go to Symbol (Cmd/Ctrl+Shift+O), with fields under their struct and methods under their `extend` block or interface.
- **Snippets**: `main`, `funct`, `struct`, `extend`, `implement`, `interface`, `if`, `ifelse`, `while`, `defer`, `var`, `const`, `global`, `import`, `println`, and more.
- **Warnings** for imports that cannot be found.

## Imports

An import such as `import "ESL/IO"` is looked up in:

1. the importing file's folder,
2. an `import` folder next to the file, or in any folder above it up to the workspace folder,
3. the folders in the `eliz.importPaths` setting.

## Settings

| Setting | Default | |
| --- | --- | --- |
| `eliz.importPaths` | `[]` | Extra folders to search for imports, relative to the workspace folder. |
| `eliz.diagnostics.unresolvedImports` | `true` | Warn when an import cannot be found. |

## Developing

```sh
npm install
npm run watch     # compile on every change
```

Press F5 in VS Code with this folder open to try the extension in a new window. `npm run package` builds `eliz.vsix`; install it with `code --install-extension eliz.vsix`.

To release: raise `version` in `package.json`, add a line to `CHANGELOG.md`, run `npm run release`, then upload `eliz-release.vsix` on the publisher page (marketplace.visualstudio.com/manage, `…` next to the extension → Update). `npm run publish` does the same from the command line once `vsce login` works; `npm run publish:openvsx` publishes to Open VSX (Cursor, VSCodium).

| Path | |
| --- | --- |
| `src/language.ts` | Keywords, built-in types and attributes. Update it when the language changes. |
| `src/parser.ts` | Finds declarations in a file (not the compiler's parser; tolerant of half-typed code). |
| `src/workspace.ts` | Reads, caches and resolves imported files. |
| `src/resolve.ts` | Name lookup and type inference. |
| `src/features/` | Completion, hover, definition, outline, parameter hints, diagnostics. |
| `language/` | The highlighting grammar, editor behavior (brackets, comments, indentation) and snippets. |
