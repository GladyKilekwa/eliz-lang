#pragma once

#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <optional>
#include <sstream>
#include <cstdint>
#include <algorithm>

#if defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || defined(__NT__)
#include <windows.h>
#define _RED 0x0C
#define _GREEN 0x0A
#define _YELLOW 0x0E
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

namespace eliz
{
    typedef enum ExceptionType
    {
        LEXICAL_EXCEPTION,
        SYNTAX_EXCEPTION,
        UNHANDLED_EXCEPTION,
        COMPILATION_ERROR,
        PREPROCESSING_ERROR
    } ExceptionType;

    const std::map<ExceptionType, std::string> ExceptionTypeToString{
        {LEXICAL_EXCEPTION, "LEXICAL_EXCEPTION"},
        {SYNTAX_EXCEPTION, "SYNTAX_EXCEPTION"},
        {UNHANDLED_EXCEPTION, "UNHANDLED_EXCEPTION"},
        {COMPILATION_ERROR, "COMPILATION_EXCEPTION"},
        {PREPROCESSING_ERROR, "PREPROCESSING_EXCEPTION"}};

    class Exception
    {
    public:
        ExceptionType type;
        std::string msg;
        std::uint64_t ln;
        std::uint64_t col;
        bool is_warning{false};
        std::optional<std::string> filename;

        Exception(ExceptionType, bool, std::string, std::optional<std::string> Filename = std::nullopt, std::uint64_t Line = 0, std::uint64_t Column = 0);
        Exception() = default;
        void log();
    };

    Exception::Exception(ExceptionType Type, bool isWarning, std::string Message, std::optional<std::string> Filename, std::uint64_t Line, std::uint64_t Column)
        : type(Type), is_warning(isWarning), msg(Message), filename(Filename), ln(Line), col(Column)
    {
    }

    void Exception::log()
    {
        std::stringstream logs;
        if (filename.has_value())
        {
            logs << "ELIZ [" << (this->is_warning ? "WARNING" : "ERROR") << "] " << (!ln ? "" : "(Line: " + std::to_string(this->ln) + " | Column: " + std::to_string(this->col) + ")") << "\n"
                 << ExceptionTypeToString.at(this->type) << ": « " << this->msg << " »\n"
                 << "In \"" << filename.value() << "\""
                 << std::endl;
        }
        else
        {
            logs << "ELIZ [" << (this->is_warning ? "WARNING" : "ERROR") << "]\n";
            logs << ExceptionTypeToString.at(this->type) << ": « " << this->msg << " »\n\n";
        }

        if (!is_warning)
            _PRINTCOLORED(logs.str().c_str(), _RED);
        else
            _PRINTCOLORED(logs.str().c_str(), _YELLOW);
    }

    class error_stack : public std::vector<Exception>
    {
    public:
        void display_each()
        {
            std::for_each(
                this->begin(),
                this->end(),
                [&](Exception &e)
                {
                    e.log();
                });
        }

        void display_each_and_exit()
        {
            display_each();
            exit(EXIT_FAILURE);
        }

        bool contains_errors()
        {
            bool res;
            for (Exception &e : (*this))
            {
                res = !e.is_warning;
            }
            return res;
        }
    };

    error_stack e_stack;
}
