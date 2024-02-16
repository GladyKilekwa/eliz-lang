#pragma once

#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <optional>
#include <sstream>
#include <cstdint>
#include <algorithm>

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
        enum ExceptionKind {
            WARNING,
            ERR
        } kind;
        
    private:
        ExceptionType type;
        std::string msg;
        uint64_t line = 1;
        uint64_t start = 0;
        uint64_t end = 1;
        
        std::optional<std::string> filename;
        std::optional<std::string> help_text;

    public:
        Exception(ExceptionType, ExceptionKind, std::string, std::optional<std::string> Filename = std::nullopt, std::uint64_t Line = 0, std::uint64_t Column = 0, std::uint64_t End = 1, std::optional<std::string> HelpMsg = std::nullopt);
        Exception() = default;

        // Print the exception to the standard output
        void log();

        const char *what();

        bool isWarning();
        bool isError();

        std::string getLine(bool log = false);
    };

    Exception::Exception(ExceptionType Type, ExceptionKind Kind, std::string Message, std::optional<std::string> Filename, std::uint64_t Line, std::uint64_t Column, std::uint64_t ColumnEnd, std::optional<std::string> HelpMsg)
        : type(Type), kind(Kind), msg(Message), filename(Filename), line(Line), start(Column), end(ColumnEnd), help_text(HelpMsg)
    {
    }

    inline bool Exception::isWarning() {
        return kind == ExceptionKind::WARNING;
    }

    inline bool Exception::isError() {
        return kind == ExceptionKind::ERR;
    }

    std::string Exception::getLine(bool log)
    {
        if (!this->filename.has_value())
            return "";

        if (!OPENED_FILES.count(this->filename.value()))
            return "";

        std::stringstream f(OPENED_FILES[this->filename.value()]);

        std::string line;
        std::stringstream ss;
        std::stringstream error_ptr;
        std::vector<std::string> lines;
        auto color = (kind == WARNING ? _YELLOW : _RED);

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
            std::cerr << std::endl;

#define ELIZ_EXCEPTION_GET_LINE_NUM(i) (uint64_t) this->line > 1 ? i + (this->line - 1) : i + 1
        for (uint64_t i = 0; i < lines.size(); i++)
        {
            uint64_t line_num = ELIZ_EXCEPTION_GET_LINE_NUM(i);
            std::string line_text = std::to_string(line_num) + std::string((std::to_string(ELIZ_EXCEPTION_GET_LINE_NUM(lines.size() - 1)).size() - std::to_string(line_num).size()) + 1, ' ') + "| ";

            ss << line_text << lines[i] << "\n";
            if (log)
            {
                if (line_num != this->line)
                {
                    std::cerr << line_text;
                    eliz::printHL(lines[i] + "\n");
                }
                else
                    _PRINTCOLORED((line_text + lines[i] + "\n").c_str(), color);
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
                    error_ptr << std::setw(line_text.size() + this->start) << ""
                              << "|\n";
                    error_ptr << std::setw(line_text.size() + this->start) << "" << this->help_text.value() << "\n\n";

                    ss << error_ptr.str();
                    if (log)
                        _PRINTCOLORED(error_ptr.str().c_str(), _CYAN);
                }
            }
        }

        return ss.str();
    }

    void Exception::log()
    {
        std::stringstream logs;

        auto color = (kind == WARNING ? _YELLOW : _RED);

        logs << "ELIZ [" << (kind == WARNING ? "WARNING" : "ERROR") << "] " << (!line ? "" : "(Line: " + std::to_string(this->line) + " | Column: " + std::to_string(this->start) + ")") << "\n";

        _PRINTCOLORED(logs.str().c_str(), color);
        logs.clear();

        std::cerr << ExceptionTypeToString.at(this->type) << ": « " << this->msg << " »"
                  << std::endl;

        if (filename.has_value())
        {
            if (line > 0)
                getLine(true);
            _PRINTCOLORED(std::string("\n|> " + fs::path(filename.value()).string() + (!line ? "" : ":"+std::to_string(line)+":"+std::to_string(start)) + "\n").c_str(), _GRAY);
        }
    }

    const char *Exception::what() {
        return this->msg.c_str();
    }
}
