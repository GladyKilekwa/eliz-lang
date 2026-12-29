// Everything the extension knows about Eliz itself. When the language changes,
// this is the file to update (and syntaxes/eliz.tmLanguage.json for colors).

export interface Word {
    name: string;
    doc: string;
}

export const KEYWORDS: Word[] = [
    { name: 'funct', doc: 'Declares a function: `funct @i32 add(a @i32, b @i32) { ... }`. A method is declared on a type: `funct @i64 String::size(self @String)`.' },
    { name: 'var', doc: 'Declares a mutable variable: `var @i32 x = 5`. The type can be left out when it can be inferred: `var s = "Hello"`.' },
    { name: 'const', doc: 'Declares an immutable variable: `const @double PI = 3.14159`.' },
    { name: 'struct', doc: 'Declares a structure: `struct Point { x @i32, y @i32 }`.' },
    { name: 'alias', doc: 'Gives a type another name: `alias str *i8`.' },
    { name: 'module', doc: 'Names the module this file belongs to: `module Main`.' },
    { name: 'import', doc: 'Imports another Eliz file: `import "ESL/IO"` or `import ESL::IO`.' },
    { name: 'global', doc: 'Makes a variable global: `global var @i32 count = 0`.' },
    { name: 'variadic', doc: 'Lets a function take any number of extra arguments: `variadic funct @void Println(fmt @*i8)`.' },
    { name: 'public', doc: 'Visible outside its module.' },
    { name: 'private', doc: 'Visible only inside its module.' },
    { name: 'local', doc: 'Visible only inside its file.' },
    { name: 'type', doc: 'Reserved for type declarations.' },
    { name: 'if', doc: 'Runs a block when a condition is true: `if x > 0 { ... } else { ... }`. Also an expression: `return if (n == 0) 1 else n`.' },
    { name: 'else', doc: 'The branch of an `if` taken when its condition is false.' },
    { name: 'while', doc: 'Repeats a block while a condition is true: `while i < 10 { ... }`.' },
    { name: 'for', doc: 'Reserved for loops.' },
    { name: 'do', doc: 'Reserved for loops.' },
    { name: 'switch', doc: 'Reserved for multi-way branches.' },
    { name: 'case', doc: 'Reserved for multi-way branches.' },
    { name: 'return', doc: 'Leaves the function, giving back a value: `return 0`.' },
    { name: 'break', doc: 'Leaves the innermost loop.' },
    { name: 'continue', doc: 'Skips to the next turn of the innermost loop.' },
    { name: 'defer', doc: 'Runs a block when the enclosing function returns: `defer { free(buffer) }`.' },
    { name: 'sizeof', doc: 'The size of a type or value, in bytes.' },
    { name: 'true', doc: 'The boolean value true.' },
    { name: 'false', doc: 'The boolean value false.' },
    { name: 'null', doc: 'The null pointer.' },
    { name: 'self', doc: 'The value a method was called on.' },
];

export const BUILTIN_TYPES: Word[] = [
    { name: 'void', doc: 'No value. The return type of a function that returns nothing.' },
    { name: 'bool', doc: 'A boolean, `true` or `false` (1 bit).' },
    { name: 'i1', doc: 'A 1-bit integer, the same as `bool`.' },
    { name: 'i8', doc: 'An 8-bit signed integer. Also a character; `*i8` is a C-style string.' },
    { name: 'i16', doc: 'A 16-bit signed integer.' },
    { name: 'i32', doc: 'A 32-bit signed integer.' },
    { name: 'i64', doc: 'A 64-bit signed integer.' },
    { name: 'float', doc: 'A 32-bit floating-point number.' },
    { name: 'double', doc: 'A 64-bit floating-point number.' },
];

/** Function attributes, written `#(name: value)` before a declaration, or `#[...]` for the whole file. */
export const ATTRIBUTES: Word[] = [
    { name: 'entry', doc: 'Marks the program\'s entry point: `#(entry: true)`.' },
    { name: 'default_ret_type', doc: 'The return type used when a function declares none: `#[default_ret_type: @i32]`.' },
];

export const FILE_EXTENSIONS = ['.elz', '.eliz', '.melz'];

/** Folder searched for imports, next to a file or in any folder above it. */
export const IMPORT_FOLDER = 'import';
