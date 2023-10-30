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
    private:
        ExceptionType type;
        std::string msg;
        std::uint64_t line;
        std::uint64_t start = 0;
        std::uint64_t end = 1;
        bool is_warning{false};
        std::optional<std::string> filename;
        std::optional<std::string> help_text;

    public:
        Exception(ExceptionType, bool, std::string, std::optional<std::string> Filename = std::nullopt, std::uint64_t Line = 0, std::uint64_t Column = 0, std::uint64_t End = 1, std::optional<std::string> HelpMsg = std::nullopt);
        Exception() = default;
        // Print the exception to the standard output
        void log();

        // Returns true if the exception is a warning
        bool isWarning();
        std::string getLine(bool log = false);
    };

    Exception::Exception(ExceptionType Type, bool isWarning, std::string Message, std::optional<std::string> Filename, std::uint64_t Line, std::uint64_t Column, std::uint64_t ColumnEnd, std::optional<std::string> HelpMsg)
        : type(Type), is_warning(isWarning), msg(Message), filename(Filename), line(Line), start(Column), end(ColumnEnd), help_text(HelpMsg)
    {
    }

    bool Exception::isWarning()
    {
        return this->is_warning;
    }

    std::string Exception::getLine(bool log)
    {
        if (!this->filename.has_value())
            return "";

        std::ifstream f(this->filename.value());
        if (!f.is_open())
            return "";

        std::string line;
        std::stringstream ss;
        std::stringstream error_ptr;
        std::vector<std::string> lines;
        auto color = (this->is_warning ? _YELLOW : _RED);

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

        ss << std::endl;
        if (log)
            std::cout << std::endl;

#define ELIZ_EXCEPTION_GET_LINE_NUM(i) (uint64_t) this->line > 1 ? i + (this->line - 1) : i + 1
        for (uint64_t i = 0; i < lines.size(); i++)
        {
            uint64_t line_num = ELIZ_EXCEPTION_GET_LINE_NUM(i);
            std::string line_text = std::to_string(line_num) + std::string((std::to_string(ELIZ_EXCEPTION_GET_LINE_NUM(lines.size() - 1)).size() - std::to_string(line_num).size()) + 1, ' ') + "| ";

            ss << line_text << lines[i] << "\n";
            if (log) {
                if (line_num != this->line) std::cout << line_text + lines[i] + "\n";
                else _PRINTCOLORED((line_text + lines[i] + "\n").c_str(), color);
            }

            if (line_num == this->line)
            {
                error_ptr << std::setw(line_text.size() + this->start) << ""
                          << std::string((this->start >= this->end ? 1 : this->end - this->start), '^') << "\n";

                ss << error_ptr.str();
                if (log)
                    _PRINTCOLORED(error_ptr.str().c_str(), _GRAY);

                if (this->help_text.has_value())
                {
                    error_ptr.str(std::string());
                    error_ptr << std::setw(line_text.size() + this->start) << "" << "|\n";
                    error_ptr << std::setw(line_text.size() + this->start) << "" << this->help_text.value() << "\n";

                    ss << error_ptr.str();
                    if (log)
                        _PRINTCOLORED(error_ptr.str().c_str(), _CYAN);
                }
            }
        }

        f.close();

        return ss.str();
    }

    void Exception::log()
    {
        std::stringstream logs;

        auto color = (is_warning ? _YELLOW : _RED);

        logs << "ELIZ [" << (this->is_warning ? "WARNING" : "ERROR") << "] " << (!line ? "" : "(Line: " + std::to_string(this->line) + " | Column: " + std::to_string(this->start) + ")") << "\n"
             << ExceptionTypeToString.at(this->type) << ": « " << this->msg << " »"
             << std::endl;

        _PRINTCOLORED(logs.str().c_str(), color);

        if (filename.has_value())
        {
            if (line > 0)
                getLine(true);
            _PRINTCOLORED(std::string("\n|> " + FS::path(filename.value()).string() + "\n").c_str(), _GRAY);
        }
    }
}
