#include <stdio.h>
#include <stdarg.h>
#include "IO.h"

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
void Println(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);

    while (*fmt != '\0')
    {
        if (*fmt == '{' && *(fmt + 2) == '}' && *(fmt + 2) != '\0')
        {
            fmt++;
            switch(*fmt)
            {
                case 'c':
                    fprintf(stdout, "%c", va_arg(args, int));
                    break;
                case 'd':
                    fprintf(stdout, "%d", va_arg(args, int));
                    break;
                case 'f':
                    fprintf(stdout, "%f", va_arg(args, double));
                    break;
                case 'p':
                    fprintf(stdout, "%p", va_arg(args, void*));
                    break;
                case 's':
                    fprintf(stdout, "%s", va_arg(args, char *));
                    break;
                default:
                    break;
            }
            fmt += 2;
            continue;
        }
        fprintf(stdout, "%c", *fmt);
        fmt++;
    }
    fprintf(stdout, "%c", '\n');
    va_end(args);
}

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
void Printf(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);

    if (fmt == NULL || !fmt) {
        return;
    }
    
    while (*fmt != '\0')
    {
        if (*fmt == '{' && *(fmt + 2) == '}' && *(fmt + 2) != '\0')
        {
            fmt++;
            switch(*fmt)
            {
                case 'c':
                    fprintf(stdout, "%c", va_arg(args, int));
                    break;
                case 'd':
                    fprintf(stdout, "%d", va_arg(args, int));
                    break;
                case 'f':
                    fprintf(stdout, "%f", va_arg(args, double));
                    break;
                case 'p':
                    fprintf(stdout, "%p", va_arg(args, void*));
                    break;
                case 's':
                    fprintf(stdout, "%s", va_arg(args, char *));
                    break;
                default:
                    break;
            }
            fmt += 2;
            continue;
        }
        fprintf(stdout, "%c", *fmt);
        fmt++;
    }
    va_end(args);
}

/*
    Eliz standard library (ESL) Prints function
    Print a string to the standard output.

    e.g: Prints("Hello, world!");
*/
void Prints(char *str)
{
    fprintf(stdout, "%s", str);
}