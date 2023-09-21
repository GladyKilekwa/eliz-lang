# Eliz-lang
## Introduction
Eliz (or Eliz-lang) is a high-level dynamic-purpose programming language originally implemented in C++.

Eliz has multiple choices for program execution:
- Transpilation
- Compilation (with LLVM)
- Interpretation

## Code example
```c++
// Hello world in Eliz
import "ESL/IO";
funct@i32 main {
    Println("Hello, world!");
}
```
Let's go through each line of the code above!
```c++
funct@i32 main {
```
Define a function named `main` of return
type `i32` (which represents a 32-bit signed integer).
```c++
Println("Hello, world!");
```
Call the eliz Println function to print the string `"Hello, world!"` to the standard output.

That's it!
## Quick start
### Variables
To declare a variable, use `var`, or `const` keyword (for immutable variables).
For example:
```c++
var@i32 x = 5;
```
This code create a mutable variable of type `ì32` named `x`, and then assign `5` to it.

### Structures
Structures are a type of data that allow you to group data together. They are defined using the following syntax:
```c++
struct MyStruct {
  a @i32,
  b @bool
}
```
In this example, the `MyStruct` structure has two fields, a and b. The a field is a 32-bit integer, and the b field is a boolean.

To create an instance of a structure, you can use the following syntax:
```c++
var@MyStruct myStruct = {10, true};
```
Once an instance of a structure has been created, you can access its fields using the following syntax:
```c++
Println("{d}", myStruct.a); // 10
Println("{d}", myStruct.b); // 1 (true)
```
You can also modify the values of the fields of a structure using the following syntax:
```c++
myStruct.a = 20;
myStruct.b = false;
```
Here are some examples of using structures:
```c++
struct Person {
  name @string,
  age @i32,
  gender @string
}

funct main {
    var@Person john = {"John Doe", 30, "male"};

    Println("{s}", john.name); // John Doe
    Println("{d}", john.age); // 30
    Println("{s}", john.gender); // Male
}
```
```c++
struct Rectangle {
  width @double,
  height @double
}

funct main {
    var@Rectangle rectangle = {10.0, 20.0};

    Println("{f}", rectangle.width); // 10.0
    Println("{f}", rectangle.height); // 20.0
}
```
### Functions
Functions are a way to group code together for reusability. The basic syntax for an Eliz function is as follows:
```c++
funct@i32 f(x @i32) {
  ....
}
```
In this example, the function `f` takes an argument x of type `i32` (32-bit signed integer) and returns an `i32` also. The body of the function is contained between the braces `{`...`}`.

To call a function, you can use the following syntax:
```c++
f(10);
```
In this example, the function `f` is called with the argument `10`.

Here are some examples of Eliz functions:
```c++
funct@i32 factorial(n @i32) {
  if (n == 0) {
    return 1;
  } else {
    return n * factorial(n - 1);
  }
}
```
```c++
funct@i32 fibonacci(n @i32) {
  if (n == 0 || n == 1) {
    return n;
  } else {
    return fibonacci(n - 1) + fibonacci(n - 2);
  }
}
```