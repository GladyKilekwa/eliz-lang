# Changelog

## Unreleased

- Variadic functions use `...` as their last parameter (`funct @void log(fmt @*i8, ...)`); the `variadic` keyword is gone.
- Only `.elz` files are Eliz files; `.eliz` and `.melz` are no longer recognized.

## 0.1.0

- Rewrote syntax highlighting with standard scopes, so every color theme colors Eliz fully. Fixed struct and module names, numbers, block comments and string placeholders.
- Added autocomplete, hover, parameter hints, go to definition, clickable imports, outline and warnings for missing imports.
- Added snippets.
- Added the Eliz icon for the extension and for Eliz files.
- Better editing: indentation, comment toggling, folding regions, auto-closing quotes only outside strings.

## 0.0.5 and earlier

- Syntax highlighting only.
