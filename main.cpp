#include <iomanip>
#include <iostream>
#include <string>
#include <sstream>
#include <ostream>
#include <vector>
#include <iterator>
#include <bits/stdc++.h>
#include "include/basic.hpp"

#ifdef defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || defined(__NT__)
#include <windows.h>
#define _RED 0x0C
#define _GREEN 0x0A
#define _YELLOW 0x0E
#define _BLUE 0x9
#define _CYAN 0xB
#define _GRAY 0x8
#define _DEFAULT 0x0F
HANDLE __h = GetStdHandle(STD_OUTPUT_HANDLE);
#define _PRINTCOLORED(_msg, _color)             \
    do                                          \
    {                                           \
        SetConsoleTextAttribute(__h, _color);   \
        std::cout << _msg;                      \
        SetConsoleTextAttribute(__h, _DEFAULT); \
    } while (false)

#elif __APPLE__ || __linux__
#define _RED 31
#define _GREEN 32
#define _YELLOW 33
#define _BLUE 34
#define _CYAN 36
#define _GRAY 90
#define _BGREEN 92
#define _DEFAULT \033[0m

#define _PRINTCOLORED(_msg, _color)                \
    do                                             \
    {                                              \
        printf("\e[1;%dm%s\033[0m", _color, _msg); \
    } while (false)

#else
#define _PRINTCOLORED(_msg, _color) \
    do                              \
    {                               \
        std::cout << _msg;          \
    } while (false)
#endif

// var@i32 x = 1000;
void printHLCode(std::string code)
{
    for (int i = 0; i < code.size(); i++)
    {
        if (code[i] == '/')
        {
            if (code[i + 1] == '/')
            {
                while (code[i] != '\n' && i != code.size())
                {
                    _PRINTCOLORED(std::string(1, code[i]).c_str(), _YELLOW);
                    if (i < code.size() - 1)
                        i++;
                    else
                        break;
                }
                if (code[i] == '\n')
                    std::cout << code[i];
            }
            else
                std::cout << code[i];
        }
        else if (code[i] == '"')
        {
            while (code[i] != '"' && i != code.size())
            {
                _PRINTCOLORED(std::string(1, code[i]).c_str(), 91);
                if (i < code.size() - 1)
                    i++;
                else
                    break;
            }

            std::cout << code[i];
        }
        else if (isdigit(code[i]))
        {
            while ((isdigit(code[i]) || code[i] == '_') && i != code.size())
            {
                _PRINTCOLORED(std::string(1, code[i]).c_str(), _GRAY);
                if (i < code.size() - 1)
                    i++;
                else
                    break;
            }

            std::cout << code[i];
        }

        else if (isalpha(code[i]))
        {
            std::string acc;
            while (isalnum(code[i]) && i != code.size())
            {
                acc.push_back(code[i]);
                if (i < code.size() - 1)
                    i++;
                else
                    break;
            }

            if (code[i] != '(') {
                if (acc == "var" || acc == "struct" || acc == "funct") {
                    _PRINTCOLORED(acc.c_str(), _BLUE);
                } else if (acc == "if" || acc == "return") {
                    _PRINTCOLORED(acc.c_str(), _RED);
                }
                else _PRINTCOLORED(acc.c_str(), _CYAN);
            }
                
            else _PRINTCOLORED(acc.c_str(), _YELLOW);
            std::cout << code[i];
        }
        else if (code[i] == '@')
        {
            while ((isalnum(code[i])) && i != code.size())
            {
                _PRINTCOLORED(std::string(1, code[i]).c_str(), _GREEN);
                if (i < code.size() - 1)
                    i++;
                else
                    break;
            }

            std::cout << code[i];
        }
        else
        {
            std::cout << code[i];
        }
    }
}

int main()
{
    std::string code = bsc::readF("main.elz").value();
    printHLCode(code);
    std::cout << std::endl;
}