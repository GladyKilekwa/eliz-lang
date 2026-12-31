// Everything the extension knows about Eliz itself. When the language changes,
// this is the file to update (and language/eliz.tmLanguage.json for colors).

export interface Word {
    name: string;
    doc: string;
}

export const KEYWORDS: Word[] = [
    { name: 'funct', doc: 'Declares a function, its return type after the parameters: `funct add(a @i32, b @i32) @i32 { ... }`, or with a one-line body: `funct square(x @i32) @i32 = x * x`. Generic: `funct<T: Shape> max(a @T, b @T) @T`.' },
    { name: 'var', doc: 'Declares a local variable: `var x @i32 = 5`. The type can be left out when it can be inferred: `var s = "Hello"`.' },
    { name: 'global', doc: 'Declares a mutable variable at the top level of a file: `global count @i32 = 0`.' },
    { name: 'const', doc: 'Declares a constant, which must have a value: `const PI @f64 = 3.141_592`.' },
    { name: 'struct', doc: 'Declares a structure: `struct Point { pub x @i32, pub y @i32 }`. Without a body it is opaque: `struct Handle;`.' },
    { name: 'interface', doc: 'Declares the functions a type must have: `interface Shape { funct area(self) @f64 }`.' },
    { name: 'extend', doc: 'Adds methods to a type: `extend Point { funct sum(self) @i32 = self.x + self.y }`. `extend Circle: Shape { ... }` also implements an interface.' },
    { name: 'alias', doc: 'Another name for a type or anything else: `alias int = @i32`, `alias say = io::println`.' },
    { name: 'module', doc: 'Names the module this file is, in snake_case: `module geometry`. The name comes from this line, not from the file name, and only a file with one can be imported.' },
    { name: 'import', doc: 'Imports a module, whose names are then qualified: `import "esl/io"` gives `io::println`. A path starting with `./` or `../` is next to the file; any other is in the library folders, such as the standard library\'s `esl/io` and `esl/string`.' },
    { name: 'as', doc: 'Renames an imported module: `import "esl/io" as out` gives `out::println`.' },
    { name: 'pub', doc: 'Makes a declaration or a field visible to the modules that import this one. Everything else is private.' },
    { name: 'if', doc: 'Runs a block when a condition is true: `if x > 0 { ... } else { ... }`. As an expression it gives a value: `return if n == 0 { 1 } else { n }`.' },
    { name: 'else', doc: 'The branch of an `if` taken when its condition is false: a block, or another `if`.' },
    { name: 'while', doc: 'Repeats a block while a condition is true: `while i < 10 { ... }`.' },
    { name: 'return', doc: 'Leaves the function, giving back a value: `return 0`.' },
    { name: 'break', doc: 'Leaves the innermost loop.' },
    { name: 'continue', doc: 'Skips to the next turn of the innermost loop.' },
    { name: 'defer', doc: 'Runs a statement or block when the enclosing function returns, the last one first: `defer { free(buffer) }`.' },
    { name: 'sizeof', doc: 'The size of a type, in bytes: `sizeof @i64`.' },
    { name: 'true', doc: 'The boolean value true.' },
    { name: 'false', doc: 'The boolean value false.' },
    { name: 'null', doc: 'The null pointer.' },
    { name: 'self', doc: 'In an `extend` block, the value a method was called on: `self` is a copy, `&self` a reference that lets the method change it.' },
];

export const BUILTIN_TYPES: Word[] = [
    { name: 'bool', doc: 'A boolean, `true` or `false`.' },
    { name: 'i8', doc: 'An 8-bit signed integer.' },
    { name: 'i16', doc: 'A 16-bit signed integer.' },
    { name: 'i32', doc: 'A 32-bit signed integer.' },
    { name: 'i64', doc: 'A 64-bit signed integer.' },
    { name: 'u8', doc: 'An 8-bit unsigned integer, a byte. `*u8` is a C string.' },
    { name: 'u16', doc: 'A 16-bit unsigned integer.' },
    { name: 'u32', doc: 'A 32-bit unsigned integer.' },
    { name: 'u64', doc: 'A 64-bit unsigned integer.' },
    { name: 'f32', doc: 'A 32-bit floating-point number.' },
    { name: 'f64', doc: 'A 64-bit floating-point number.' },
    { name: 'rune', doc: 'One Unicode character: `\'é\'`.' },
    { name: 'str', doc: 'A string: UTF-8 bytes and a length (`.len`). Indexing it gives a byte, `@u8`.' },
];

/** Attributes, written `#(name)` or `#(name: value)` before a declaration, or before `module` for the whole file. */
export const ATTRIBUTES: Word[] = [
    { name: 'entry', doc: 'Marks the program\'s entry point: `#(entry)`.' },
    { name: 'no_prelude', doc: 'Before `module`: the file does without the prelude, which otherwise makes `print`, `println`, `eprint` and `eprintln` available with no import: `#(no_prelude)`.' },
];

export const FILE_EXTENSIONS = ['.elz'];

/** A library folder, such as the repository's `lib/`, holding the standard library in `esl/`. */
export const LIBRARY_FOLDER = 'lib';

/** The prelude, a library file every file sees without importing it, unless it says `#(no_prelude)`. */
export const PRELUDE = 'esl/prelude';
