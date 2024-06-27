#pragma once

#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <optional>
#include <sstream>
#include <cstdint>
#include <algorithm>

#include "Loc.h"
#include "Fmt.h"
#include "Eliz.h"
#include <iomanip>

namespace eliz
{
    enum class ExceptionKind {
        Help,
        Warning,
        Error
    };

    enum class ExceptionType {
        LexicalException,
        SyntaxException,
        CompilationException,
        UnhandledException
    };

    const static std::map<ExceptionType, std::string_view> ExceptionTypeToString {
        {ExceptionType::LexicalException, "LexicalException"},
        {ExceptionType::SyntaxException, "SyntaxException"},
        {ExceptionType::CompilationException, "CompilationException"},
        {ExceptionType::UnhandledException, "UnhandledException"}
    };

    // An exception object in Eliz
    class Exception {
    private:
        ExceptionKind _kind;
        ExceptionType _type;
        std::string _msg;
        Loc _loc;
        std::string _help_message;

    public:
        Exception(ExceptionType type, ExceptionKind kind, std::string message, Loc location = Loc(), std::string helpMessage = "");
        Exception() = default;

        // Print the exception to the standard output
        void log();

        inline const char *what();

        inline bool isHelp();
        inline bool isWarning();
        inline bool isError();

        inline ExceptionKind getKind();
        inline ExceptionType getType();
        inline Loc getLoc();
        std::string getLineStr(bool log = false);
    };

    Exception::Exception(ExceptionType type, ExceptionKind kind, std::string message, Loc location, std::string helpMessage)
        :   _type(type),
            _kind(kind),
            _msg(message),
            _loc(location),
            _help_message(helpMessage)
    {}

    inline bool Exception::isHelp() {
        return _kind == ExceptionKind::Help;
    }

    inline bool Exception::isWarning() {
        return _kind == ExceptionKind::Warning;
    }

    inline bool Exception::isError() {
        return _kind == ExceptionKind::Error;
    }

    std::string Exception::getLineStr(bool log)
    {
        if (_loc.path.empty() || open_files_content.count(_loc.path) == 0)
            return "";

        std::stringstream f (open_files_content.at(_loc.path));
        std::string line;
        std::stringstream ss;
        std::vector<std::string> lines;
        int color = (
            _kind == ExceptionKind::Help ?
            _CYAN : _kind == ExceptionKind::Warning  ?
            _YELLOW :
            _RED
        );
        int num_lines = (_loc.line_end - _loc.line_start) + 1;

        // Skip lines until `_loc.line_start`
        f.seekg(std::ios::beg);
        for (uint64_t i = 1; i < _loc.line_start && !f.eof(); ++i) {
            f.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        }

        // Get all the required lines in the file content
        while (lines.size() < num_lines && !f.eof()) {
            std::getline(f, line);
            lines.push_back(line);
        }

        ss << std::endl;
        if (log) std::cerr << std::endl;

        for (uint64_t i = 0; i < lines.size(); i++)
        {
            std::stringstream error_ptr;
            uint64_t line_num = _loc.line_start + i;
            std::string line_text =
                std::string(1 + (std::to_string(_loc.line_end).size() - std::to_string(line_num).size()), ' ')
                + std::to_string(line_num)
                + " | ";

            ss << line_text << lines[i] << "\n";
            if (log) {
                std::cerr << line_text;
                eliz::printHL(lines[i] + "\n");
                // _PRINTCOLORED((line_text + lines[i] + "\n").c_str(), color);
            }

            if (line_num == _loc.line_start) {
                error_ptr
                    << std::setw(line_text.size() + _loc.col_start - 1) << ""
                    << std::string((_loc.line_end > _loc.line_start ? (lines[i].size() - _loc.col_start) : (_loc.col_end - _loc.col_start)) + 1, '^')
                    << '\n';

                if (!_help_message.empty())
                    error_ptr
                        << std::setw(line_text.size() + _loc.col_start - 1) << ""
                        << _help_message << '\n';
                ;
            } else if (line_num == _loc.line_end) {
                error_ptr
                    << std::setw(line_text.size()) << ""
                    << std::string(_loc.col_end + 1, '^')
                    << "\n"
                ;
            } else {
                error_ptr
                    << std::setw(line_text.size()) << ""
                    << std::string(lines[i].size(), '^')
                    << "\n"
                ;
            }

            ss << error_ptr.str();
            if (log) {
                _PRINTCOLORED(error_ptr.str().c_str(), color);
            }


            // if (!_help_message.empty())
            // {
            //     error_ptr.str(std::string());
            //     error_ptr << std::setw(line_text.size() + _loc.col_start) << ""
            //                 << "|\n";
            //     error_ptr << std::setw(line_text.size() + _loc.col_start) << "" << _help_message << "\n\n";

            //     ss << error_ptr.str();
            //     if (log)
            //         _PRINTCOLORED(error_ptr.str().c_str(), _CYAN);
            // }
        }

        return ss.str();
    }

    void Exception::log()
    {
        std::stringstream logs;

        int color = 0;

        switch (_kind)
        {
        case ExceptionKind::Help:
            color = _CYAN;
            break;

        case ExceptionKind::Warning:
            color = _YELLOW;
            break;

        case ExceptionKind::Error:
            color = _RED;
            break;
        }

        std::cerr << '\n';
        
        logs << "Eliz [" << (
            _kind == ExceptionKind::Warning ? "warning" :
                _kind == ExceptionKind::Help ? "help" :
                                               "error"
            ) << "] " << (_loc.line_start == 0 ? "" : "(Ln " + std::to_string(_loc.line_start) + ", Col " + std::to_string(_loc.col_start) + ")") << "\n";

        _PRINTCOLORED(logs.str().c_str(), color);
        logs.clear();

        std::cerr << ExceptionTypeToString.at(_type) << ": « " << _msg << " »\n";

        if (!_loc.isDefault()) {
            getLineStr(true);
            _PRINTCOLORED(("\n|> " + _loc.toString() + "\n").c_str(), _GRAY);
        }

        std::cerr << '\n';
    }

    const char *Exception::what() {
        return _msg.c_str();
    }
}
