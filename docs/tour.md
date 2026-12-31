# A tour of Eliz

This tour shows the whole language through short examples. It assumes you have written programs
in some other language. Every example here compiles as it stands: a piece without `funct main` is
the inside of one.

## Running a program

```eliz
funct main() {
    println("hello")
}
```

```sh
eliz run hello.elz            # build it, then run it
eliz build hello.elz -o hello # just build it
eliz build hello.elz -O       # optimised (-O0 to -O3, or --release)
eliz fmt hello.elz            # put it in Eliz's one style; eliz fmt --check only says if it isn't
```

`println` and `print` are always there. Everything else comes from a module: `import "esl/io"`
gives `io::println`, `io::read_line` and more.

`main` can take the program's arguments, and can give back an exit code:

```eliz
funct main(args @[]str) @i32 {
    for arg in args {
        println(arg)
    }
    return 0
}
```

## Values and variables

A type is written after `@`. Most of the time it can be left out, as the value says what it is.

```eliz
const name = "kim"          // can't change
var count = 0               // can change
var ratio @f64 = 1          // an f64, though 1 is written without a point
count += 1
ratio = ratio / 4
const label @str            // a const can be given its value later, once, on every path
if count > 0 { label = "some" } else { label = "none" }
println(f"{name} {count} {ratio} {label}")
```

Every operator that works on two numbers has an assigning form: `+=`, `-=`, `*=`, `/=`, `%=`, and for
whole numbers `&=`, `|=`, `^=`, `<<=` and `>>=`.

A `var` that never changes gets a warning, with a fix that makes it a `const`. A variable that's
never used gets one too. Call a value `_` when only the work that makes it matters:
`const _ = save()`.

The numbers are `i8` `i16` `i32` `i64`, `u8` `u16` `u32` `u64`, `f32` and `f64`. There are also
`bool`, `rune` (one character) and `str` (text). A whole number literal is an `i32` and one with
a point is an `f64`, unless something says otherwise.

A conversion that can't lose anything happens by itself. One that can is a warning, and
`@T(value)` makes it on purpose:

```eliz
const small @i32 = 300
const wide @i64 = small     // fine: an i64 holds every i32
const byte = @u8(small)     // on purpose: 300 doesn't fit in a u8, so this is 44
const half = @f64(small) / 2.0
println(f"{wide} {byte} {half}")
```

Globals are written outside functions: `const LIMIT = 5`, or `global counter @i32 = 0` for one that
changes.

## Functions

```eliz
funct add(a @i32, b @i32) @i32 {
    return a + b
}

funct double(x @i32) = x * 2              // one expression: it returns what that gives, an i32

funct divide(a @i32, b @i32) @(i32, i32) = (a / b, a % b)

funct total(numbers ...@i32) @i32 {       // any number of arguments, as a slice
    var sum = 0
    for n in numbers { sum += n }
    return sum
}

funct main() {
    const (q, r) = divide(17, 5)
    println(f"{add(1, 2)} {double(4)} {q} {r} {total(1, 2, 3)}")
}
```

A function written `= expr` can leave out its return type, and returns what the expression gives.
One that calls itself needs it written, as its type would depend on itself. A body in `{ }`
always says what it returns, or returns nothing.

A tuple's parts can also be read with `.0` and `.1`, though unpacking them into names reads better.

## Text

A `str` is UTF-8 text. `text.len` counts bytes, `text[i]` reads one byte, and `for r in text` goes
through it one character (rune) at a time.

```eliz
const word = "héllo"
for r in word {
    print(f"{r} ")
}
println(f"{word.len} bytes, {word.runes().len()} runes")
```

An f-string puts values in text: `f"{x}"`, `f"{price:.2}"` for two decimals, `f"{name:10}"` for
at least 10 characters (numbers line up on the right, the rest on the left; `<`, `>` or `^` before
the width says which), and `f"{n:05}"` to pad a number with zeros. Lists, tuples and
structs show their insides, and a struct can say how it looks with `funct to_text(self) @str`.

```eliz
const name = "Ada"
const line = f"{name} has {name.len} letters, and {"text " + "joins"} with +"
println(line)

const csv = "a, b,c"
for part in csv.split(",") {
    print(f"[{part.trim()}]")
}
println("")
println(f"{csv.contains("b")} {csv.find("c") else 0} {csv.replace(",", ";")} {csv.to_upper()}")
println(f"{"42".to_int() else 0} {"2.5".to_float() else 0.0} {csv[0..1]}")
```

Text also has `starts_with`, `ends_with`, `part(from, to)`, `lines`, `repeat`, `to_lower` and
`is_empty`, and `string::join(pieces, ", ")` joins a slice of text. Runes have `is_digit`,
`is_letter`, `is_space`, `is_upper`, `to_upper`, `digit` and `to_str`.

## Choosing and repeating

`if` works as a statement and as a value:

```eliz
const n = 7
const size = if n > 5 { "big" } else { "small" }
if n % 2 == 0 {
    println("even")
} else if n > 5 {
    println(f"odd and {size}")
}
```

Loops count through ranges, or go through lists:

```eliz
for i in 0..3 { print(f"{i} ") }        // 0 1 2
for i in 1..=3 { print(f"{i} ") }       // 1 2 3
for i in 10..0 by -5 { print(f"{i} ") } // 10 5
println("")

const names @[]str = {"ann", "bo"}
for i, name in names {
    println(f"{i}: {name}")
}

var tries = 0
while tries < 10 {
    tries += 1
    if tries == 2 { continue }
    if tries == 4 { break }
}
println(f"{tries}")
```

`defer` runs something when the block ends, however it ends:

```eliz
funct work() {
    println("start")
    defer println("cleaned up")
    println("working")
}
```

`switch` picks one case. Cases name values, several at once, or ranges. Used as a value, each case
gives one with `=`:

```eliz
funct describe(n @i32) @str = switch n {
    case 0 = "none"
    case 1, 2, 3 = "a few"
    case 4..=9 = "several"
    else = "lots"
}

funct main() {
    switch describe(5) {
        case "several" { println("several it is") }
        else { println("something else") }
    }
}
```

## Structs

```eliz
struct Point {
    x @i32
    y @i32
}

struct Options {
    verbose @bool = false     // a field with a default can be left out
    level @i32 = 1
}

extend Point {
    funct origin() @Point = @Point { x: 0, y: 0 }    // no self: called as Point::origin()

    funct sum(self) @i32 = self.x + self.y

    funct move(&self, dx @i32, dy @i32) {            // &self: it changes the point
        self.x += dx
        self.y += dy
    }
}

funct main() {
    var p = @Point { x: 1, y: 2 }
    p.move(10, 20)
    const x = 5
    const y = 6
    const q = @Point { y, x }                         // names fill the fields they name
    println(f"{p} {p.sum()} {Point::origin()} {q} {@Point {3, 4}}")
    println(f"{@Options { level: 3 }} {p == q}")
}
```

`==` compares structs, tuples, arrays and slices part by part.

Fields and functions are private to their file unless marked `pub`. A struct with fields hidden
from a file can only be built in its own file.

A `const` field is given when the struct is made and never changes after, even inside its own
methods. With `pub`, anyone can read it, with no getter and no copy:

```eliz
struct App {
    pub const name @str
    pub const retries @i32 = 3    // const fields can have defaults too
    pub version @str
}

funct main() {
    var app = @App { name: "eliz", version: "0.1" }
    app.version = "0.2"           // app.name = "x" would be an error
    println(f"{app.name} {app.version} {app.retries}")
}
```

## Enums

```eliz
enum Direction { North, East, South, West }

enum Code @u8 { Ok = 0, Moved = 30, Missing = 40, Gone }    // Gone is 41

extend Direction {
    funct opposite(self) @Direction = switch self {
        case North = Direction::South
        case South = Direction::North
        case East = Direction::West
        case West = Direction::East
    }
}

funct main() {
    const d = Direction::East
    println(f"{d} -> {d.opposite()}, {@u8(Code::Gone)}")
}
```

A switch on an enum has to handle every member, or have an `else`.

## Arrays, slices, Lists and Maps

An array has a fixed length, `@[4]i32`. A slice, `@[]i32`, points at items kept somewhere else.
`a[from..to]` is a slice of part of an array, a slice, a List, or a str.

A `List<T>` grows as it's given more:

```eliz
var numbers = List::of({5, 3, 8})
numbers.push(1)
numbers[0] = 4
println(f"{numbers} {numbers.len()} {numbers[1..3]}")

const tens = numbers.map(funct(x) = x * 10)
const big = numbers.filter(funct(x) = x > 3)
const sum = numbers.fold(0, funct(total, x) = total + x)
var sorted = numbers.copy()
sorted.sort()
println(f"{tens} {big} {sum} {sorted} {numbers.contains(8)}")

var words @List<str> = List::new()
words.push("fig")
const last = words.pop() else "none"
println(last)
```

Lists also have `get` and `remove` (each gives `null` when there's nothing there), `insert`,
`set`, `clear`, `reverse`, `sort_by`, `any`, `all_are`, `find` and `all()`, the slice of
everything in it.

A `Map<K, V>` finds values by key. Keys can be numbers, `bool`, `rune`, `str` or enums.

```eliz
var ages @Map<str, i32> = Map::new()
ages.set("kim", 30)
ages.set("bo", 25)
println(f"{ages.get("kim") else 0} {ages.has("ann")} {ages.len()}")
for (name, age) in ages.entries() {
    println(f"{name}: {age}")
}
```

A `Set<T>` holds each value once, in the order they were added, with `add`, `has`, `remove`,
`union`, `intersection` and `difference`:

```eliz
var seen = Set::of({"a", "b", "a"})
seen.add("c")
println(f"{seen} {seen.has("b")}")
```

Reading past the end of an array, slice, str or List stops the program and says where:
`error: index 5 is out of range, as the length is 3, at main.elz:4:13`. So does dividing a whole
number by zero.

## Who owns what

Eliz has no garbage collector and no `free`. Each value has one owner, and it's dropped (its
memory freed) when its owner's block ends.

- Storing a value in a new place hands it over when that's the last use of the old place.
  Otherwise it's copied, and a copy that costs something is a warning, with the fix `.copy()` to
  say you meant it.
- A function's parameters are lent: the function can read them, but doesn't own them.
- Values made in the middle of a line, such as `"a" + "b"` passed straight to a function, are
  dropped when that line is done.
- A List is never copied without `.copy()`, as copying one can be costly.

```eliz
funct shout(text @str) @str = text.to_upper()     // text is lent

funct main() {
    const first = "kim".to_upper()   // owns its text
    const kept = first               // the last use of first, so it's handed over, not copied
    const again = shout(kept)        // kept is only lent
    println(f"{kept} {again}")
}                                    // kept and again are dropped here
```

A struct can say what to do when it's dropped, with `funct drop(&self)`. That's for things such as
files or memory from C; the compiler calls it, never your code.

## Unions and optionals

A union holds one of several types. An optional, `@?T`, is a `T` or `null`.

```eliz
struct Circle { radius @f64 }
struct Rect { w @f64, h @f64 }
alias Shape = @Circle | Rect

funct area(s @Shape) @f64 = switch s {
    case Circle as c = 3.14159 * c.radius * c.radius
    case Rect as r = r.w * r.h
}

funct find(names @[]str, wanted @str) @?u64 {
    for i, name in names {
        if name == wanted { return i }
    }
    return null
}

funct main() {
    const shapes @[]Shape = {@Circle { radius: 1.0 }, @Rect { w: 2.0, h: 3.0 }}
    for s in shapes {
        println(f"{area(s):.2}")
    }

    const names @[]str = {"ann", "bo"}
    const at = find(names, "bo")
    if at != null {
        println(f"found at {at}")     // in here, at is a u64
    }
    println(f"{find(names, "zed") else 99}")
}
```

`is` and `!= null` narrow a value: after the check, the compiler knows which type it holds, so
`if s is Circle { s.radius }` works. Fields narrow too: `if p.name != null { p.name.len }`.

`x else fallback` gives `x`, or the fallback when it's `null`. The fallback can be a block that
leaves: `const n = find(names, "bo") else { return }`.

A union of structs that all have a method, with the same parameters, can call it straight away:
`s.area()` on a `Shape` calls the right one.

## Errors

A function that can fail says what it fails with. `fail` gives back an error, `try` passes one up,
and `else` catches one.

```eliz
struct ParseError { why @str }

funct digit(r @rune) @i32 fails ParseError {
    if !r.is_digit() { fail @ParseError { why: f"'{r}' isn't a digit" } }
    return @i32(r) - @i32('0')
}

funct twice(r @rune) @i32 fails ParseError {
    const n = try digit(r)          // a ParseError goes on up to the caller
    return n * 2
}

funct main() {
    println(f"{twice('4') else -1}")
    const n = twice('x') else as e {
        println(e.why)
        return
    }
    println(f"{n}")
}
```

A failing call can't be ignored. `main` can fail too: `funct main() fails FileError` prints the
error and exits with 1 if it does.

## Generics and interfaces

```eliz
interface Shape {
    funct area(self) @f64
}

struct Square { side @f64 }

extend Square: Shape {
    funct area(self) @f64 = self.side * self.side
}

funct<T> largest(first @T, rest ...@T) @T {
    var best = first
    for x in rest {
        if x > best { best = x }
    }
    return best
}

funct<T: Shape> total(items ...@T) @f64 {       // T has to be a Shape
    var sum = 0.0
    for item in items { sum += item.area() }
    return sum
}

struct Pair<A, B> { first @A, second @B }

extend Pair<A, B> {
    funct swapped(self) @Pair<B, A> = @Pair<B, A> { first: self.second.copy(), second: self.first.copy() }
}

funct main() {
    println(f"{largest(3, 9, 2)} {largest(1.5, 0.5)}")
    println(f"{total(@Square { side: 2.0 }, @Square { side: 3.0 })}")
    const p = @Pair<i32, str> { first: 1, second: "one" }
    println(f"{p.swapped()}")
}
```

An interface is also a type of its own. A `Shape` holds any type that is one, and calls that
type's functions, so one List can hold squares and circles, and other modules can add more kinds:

```eliz
interface Shape {
    funct area(self) @f64
    funct to_text(self) @str      // with this, a Shape can go in an f-string
}

struct Square { side @f64 }
struct Circle { radius @f64 }

extend Square: Shape {
    funct area(self) @f64 = self.side * self.side
    funct to_text(self) @str = f"square {self.side}"
}

extend Circle: Shape {
    funct area(self) @f64 = 3.14159 * self.radius * self.radius
    funct to_text(self) @str = f"circle {self.radius}"
}

funct main() {
    var shapes @List<Shape> = List::new()
    shapes.push(@Square { side: 2.0 })
    shapes.push(@Circle { radius: 1.0 })
    for s in shapes {
        println(f"{s}: {s.area():.2}")
    }
}
```

A union says exactly which types a value can be, and a switch on one must handle each. An
interface leaves that open. Two Shapes can't be compared with `==`, as they may hold different
types.

The types are worked out from the arguments, or from where the result is kept. When nothing says,
they can be written: `largest!<i64>(1, 2)`, or `@List<str>::new()`.

## Functions as values

```eliz
funct apply(f @funct(i32) i32, x @i32) @i32 = f(x)

funct main() {
    const offset = 10
    const add = funct(x @i32) @i32 = x + offset     // takes a copy of offset
    println(f"{apply(add, 1)}")

    var total = 0
    const bump = funct(by @i32) with &total { total += by }   // shares total, to change it
    bump(3)
    bump(4)
    println(f"{total}")
}
```

## Modules

A file that starts with `module shapes` is a module. Another file imports it by its path, and uses
what it marks `pub` through its name:

```
import "./shapes"            // shapes::Square, shapes::total
import "./shapes" as geo     // geo::Square
```

The standard library:

| Module | What's in it |
| --- | --- |
| `esl/io` | `print`, `println`, `read_line`, `read_all` |
| `esl/string` | `Builder`, `join`, `compare`, and the methods on `str` and `rune` |
| `esl/list`, `esl/map`, `esl/set` | `List`, `Map` and `Set`, which are always there |
| `esl/fs` | `read`, `write`, `append`, `exists` and `delete`, failing with `FileError` |
| `esl/os` | `exit`, `env` |
| `esl/math` | `sqrt`, `pow`, `floor`, `ceil`, `round`, `sin`, `cos`, `tan`, `atan2`, `exp`, `ln`, `PI`, `E`, and `min`, `max`, `abs`, `clamp` for any number |
| `esl/time` | `now` and `millis` since 1970, and `sleep` |
| `esl/random` | `Random`, seeded with `new(seed)` or `from_time()`, giving `next`, `int`, `float`, `chance` and `pick` |

## Talking to C

A function declared without a body is a C function:

```eliz
funct printf(format @*u8, ...) @i32;
funct puts(text @*u8) @i32;

funct main() {
    printf("%d %s\n", 42, "from C")
    puts("text literals are C strings too")
}
```

`@str(p)` turns a C string into a `str`, and `text.to_c()` gives a copy that ends in a zero byte.
`#(c_name: "exit")` before a declaration gives a C function another name in Eliz. Pointers are
`@*T`: `&x` takes one, `*p` reads through it, and `p.x` reaches a field through it.
