# Examples

| File | |
| --- | --- |
| `hello.elz` | Hello world |
| `variables.elz` | Variables, constants, globals, literals, runes, `str`, conversions |
| `functions.elz` | Functions, `= expression` bodies, `if` as a value, typed `...@T`, C declarations |
| `structs.elz` | Structures, struct literals, `extend` blocks, `self` and `&self`, opaque structs |
| `interfaces.elz` | `interface`, `extend T: Interface`, generic constraints |
| `control_flow.elz` | `if`/`else`, `while`, `break`, `continue`, `defer` |
| `pointers_arrays.elz` | Pointers, `&` and `*`, arrays, tuples, `sizeof` |
| `generics.elz` | Generic structures and functions, inferred and `!<T>` type arguments |
| `modules.elz` | `import`, `as`, qualified names, `alias` (imports `geometry.elz`) |
| `geometry.elz` | A module: `module`, `pub`, `pub alias` |
| `all.elz` | Everything above in one file |

They follow the new syntax of the rewrite, which the compiler in `src/` is being built for.

```sh
./build.sh run examples/hello.elz
```
