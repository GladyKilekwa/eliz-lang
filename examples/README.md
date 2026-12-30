# Examples

| File | |
| --- | --- |
| `hello.elz` | Hello world |
| `variables.elz` | Variables, constants, globals, literals, casts |
| `functions.elz` | Functions, one-line bodies, `if` expressions, declarations, variadic `...` |
| `structs.elz` | Structures, struct literals, methods, `&self`, opaque structs |
| `control_flow.elz` | `if`/`else`, `while`, `break`, `continue`, `defer` |
| `pointers_arrays.elz` | Pointers, `&` and `*`, arrays, tuples, `sizeof` |
| `generics.elz` | Generic structures and functions, `!<T>` calls |
| `all.elz` | Everything above in one file |

They follow the syntax of the original compiler, with newlines instead of `;`. Update them as the language changes.

```sh
./build.sh run examples/hello.elz
```
