#pragma once

#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <optional>
#include <sstream>
#include <cstdint>
#include <algorithm>

#ifdef __ELIZ_WINDOWS__
#include <windows.h>
#define _RED 0x0C
#define _GREEN 0x0A
#define _YELLOW 0x0E
// TODO
#define _BLUE 0x0
#define _CYAN 0x0
// ...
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

    // An exception object in Eliz
    class Exception
    {
    public:
        ExceptionType type;
        std::string msg;
        std::uint64_t line;
        std::uint64_t start = 0;
        std::uint64_t end = 1;
        bool is_warning{false};
        std::optional<std::string> filename;

        Exception(ExceptionType, bool, std::string, std::optional<std::string> Filename = std::nullopt, std::uint64_t Line = 0, std::uint64_t Column = 0, std::uint64_t End = 1);
        Exception() = default;
        void log();
        std::string getLine();
    };

    Exception::Exception(ExceptionType Type, bool isWarning, std::string Message, std::optional<std::string> Filename, std::uint64_t Line, std::uint64_t Column, std::uint64_t ColumnEnd)
        : type(Type), is_warning(isWarning), msg(Message), filename(Filename), line(Line), start(Column), end(ColumnEnd)
    {
    }

    std::string Exception::getLine()
    {
        if (!this->filename.has_value())
            return "";

        std::ifstream f(this->filename.value());
        if (!f.is_open())
            return "";

        std::string line;
        std::stringstream ss;
        ss << '\n';
        std::vector<std::string> lines;

        f.seekg(std::ios::beg);
        if (this->line > 1)
        {
            for (uint64_t i = 0; i < this->line - 2 && !f.eof(); ++i)
            {
                f.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            }
        }

        while (lines.size() < 3 && !f.eof())
        {
            std::getline(f, line);
            lines.push_back(line);
        }

        for (uint64_t i = 0; i < lines.size(); i++)
        {
            uint64_t line_num = this->line > 1 ? i + (this->line - 1) : i + 1;
            std::string line_text = std::to_string(line_num) + " | ";

            ss << line_text << lines[i] << "\n";
            if (line_num == this->line)
            {
                ss << std::setw(line_text.size() + this->start) << "" << std::string((this->start >= this->end ? 1 : this->end - this->start), '^') << std::endl;
            }
        }

        f.close();

        ss << '\n';
        return ss.str();
    }

    void Exception::log()
    {
        std::stringstream logs;
        if (filename.has_value())
        {
            logs << "ELIZ [" << (this->is_warning ? "WARNING" : "ERROR") << "] " << (!line ? "" : "(Line: " + std::to_string(this->line) + " | Column: " + std::to_string(this->start) + ")") << "\n"
                 << ExceptionTypeToString.at(this->type) << ": « " << this->msg << " »\n"
                 << (!line ? "" : getLine())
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
}
