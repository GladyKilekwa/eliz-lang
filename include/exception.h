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
        Exception& log();

        // Exit the current process
        void abort();

        inline const char* what();

        inline bool isHelp();
        inline bool isWarning();
        inline bool isError();

        inline ExceptionKind getKind();
        inline ExceptionType getType();
        inline Loc getLoc();
        void logLine();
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

    void Exception::logLine() {
        if (_loc.path.empty() || open_files_content.count(_loc.path) == 0)
            return;

        std::stringstream f (open_files_content.at(_loc.path));
        std::string line;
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

        std::cout << "\n";

        for (uint64_t i = 0; i < lines.size(); i++) {
            uint64_t line_num = _loc.line_start + i;

            std::string line_text =
                std::string(std::to_string(_loc.line_end).size() - std::to_string(line_num).size() + 1, ' ')
                + std::to_string(line_num)
                + " | ";

            std::cout << line_text;
            eliz::printHL(lines[i]);
            std::cout << "\n";

            if (line_num == _loc.line_start) {
                    _PRINTCOLORED(
                        (
                            std::string(line_text.size() + _loc.col_start - 1, ' ') + 
                            std::string(_loc.line_end > _loc.line_start ? (lines[i].size() - _loc.col_start + 1) : (_loc.col_end - _loc.col_start), '^') +
                            '\n'
                        ).c_str(),
                        color
                    );

                if (!_help_message.empty())
                    _PRINTCOLORED(
                        // << std::setw(line_text.size() + _loc.col_start - 1)
                        (
                            std::string(line_text.size() + _loc.col_start - 1, ' ') +
                            _help_message +
                            '\n'
                        ).c_str(),
                        color
                    );

            } else if (line_num == _loc.line_end) {
                _PRINTCOLORED(
                    // << std::setw(line_text.size())
                    (
                        std::string(line_text.size(), ' ') +
                        std::string(_loc.col_end, '^') +
                        '\n'
                    ).c_str(),
                    color
                );
            } else {
                _PRINTCOLORED(
                    // << std::setw(line_text.size())
                    (
                        std::string(line_text.size(), ' ') +
                        std::string(lines[i].size(), '^') +
                        '\n'
                    ).c_str(),
                    color
                );
            }
        }

        
    }

    Exception& Exception::log() {
        std::stringstream logs;

        int color = 0;

        switch (_kind) {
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

        std::cout << '\n';
        
        logs << "Eliz [" << (
            _kind == ExceptionKind::Warning ? "warning" :
                _kind == ExceptionKind::Help ? "help" :
                                               "error"
            ) << "] " << (_loc.isDefault() ? "" : 
            
            "(Ln " + std::to_string(_loc.line_start) + ", Col " + std::to_string(_loc.col_start) + ")") << "\n";

        _PRINTCOLORED(logs.str().c_str(), color);
        logs.clear();

        std::cout << ExceptionTypeToString.at(_type) << ": « " << _msg << " »\n";

        if (!_loc.isDefault()) {
            logLine();
            _PRINTCOLORED(("\n|> " + _loc.toString() + "\n").c_str(), _GRAY);
        }

        std::cout << '\n';

        return *this;
    }

    const char* Exception::what() {
        return _msg.c_str();
    }

    void Exception::abort() {
        exit(isError());
    }
}
