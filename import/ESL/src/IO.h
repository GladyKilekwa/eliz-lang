
#ifndef __ESL_IO
#define __ESL_IO
#include <stdio.h>
#include <stdarg.h>

/*
    This file is part of the Eliz programming language
                HYCO-CORP 2023
*/

/*
    Eliz standard library (ESL) Println function
    Print a formatted string to the standard output, and append a new line

    Format options:
    * {d}: For digits
    * {s}: For strings
    * {f}: For floating point values
    * {p}: For pointers
    
    e.g: Println("{d}, {s}, {f}", 42, "Eliz", 3.14);
*/
void Println(const char *fmt, ...);
/*
    Eliz standard library (ESL) Printf function
    Print a formatted string to the standard output.

    Format options:
    * {d}: For digits
    * {s}: For strings
    * {f}: For floating point values
    * {p}: For pointers
    
    e.g: Printf("{d}, {s}, {f}", 42, "Eliz", 3.14);
*/
void Printf(const char *fmt, ...);
/*
    Eliz standard library (ESL) Prints function
    Print a string to the standard output.

    e.g: Prints("Hello, world!");
*/
void Prints(char *str);
#endif // __ESL_IO