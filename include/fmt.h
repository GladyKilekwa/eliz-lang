#pragma once

#include "Eliz.h"

#ifdef __ELIZ_WINDOWS__
#define _RED 0x0C
#define _GREEN 0x0A
#define _YELLOW 0x0E
#define _BLUE 0x9
#define _CYAN 0xB
#define _GRAY 0x8
#define _PINK 0x0D

#define _BRIGHT_RED 0x4

#define _DEFAULT 0x0F
HANDLE __h = GetStdHandle(STD_OUTPUT_HANDLE);
#define _PRINTCOLORED(_msg, _color)             \
    do                                          \
    {                                           \
        SetConsoleTextAttribute(__h, _color);   \
        std::cout << _msg;                      \
        SetConsoleTextAttribute(__h, _DEFAULT); \
    } while (false)

#elif defined(__ELIZ_APPLE__) || defined(__ELIZ_LINUX__)
#define _RED 31
#define _GREEN 32
#define _YELLOW 33
#define _BLUE 34
#define _CYAN 36
#define _GRAY 90
#define _PINK 95

#define _BRIGHT_RED 91

#define _DEFAULT \033[0m

#define _PRINTCOLORED(_msg, _color)                \
    do                                             \
    {                                              \
        printf("\e[1;%dm%s\033[0m", _color, _msg); \
    } while (false)

#else
#define _PRINTCOLORED(_msg, _color) \
    do {                            \
        std::cout << _msg;          \
    } while (false)
#endif

namespace eliz
{
    bool debug(std::string label)
    {
        DEBUG << "ELIZ-CHECKPOINT: " << label << "\n";
        return true;
    }

    enum class THLTokenType
    {
        NONE = 0,
        THL_KEYWORD_1 = 1,
        THL_KEYWORD_2 = 2,
        THL_STRING = 3,
        THL_NUMBER = 4,
        THL_COMMENT = 5,
        THL_WHITESPACE = 6,
        THL_IDENTIFIER = 7,
        THL_OTHER = 8
    };

    struct THLToken
    {
    public:
        THLTokenType type = THLTokenType::NONE;
        std::string text;

        THLToken(THLTokenType Type = THLTokenType::NONE, std::string Text = "")
            : type(Type), text(Text) {}

        void print()
        {
            switch (this->type)
            {
            case THLTokenType::THL_KEYWORD_1:
                _PRINTCOLORED(text.c_str(), _BLUE);
                break;

            case THLTokenType::THL_KEYWORD_2:
                _PRINTCOLORED(text.c_str(), _PINK);
                break;

            case THLTokenType::THL_COMMENT:
                _PRINTCOLORED(text.c_str(), _GRAY);
                break;

            case THLTokenType::THL_IDENTIFIER:
                _PRINTCOLORED(text.c_str(), _CYAN);
                break;

            case THLTokenType::THL_NUMBER:
                _PRINTCOLORED(text.c_str(), _RED);
                break;

            case THLTokenType::THL_STRING:
                _PRINTCOLORED(text.c_str(), _BRIGHT_RED);
                break;

            case THLTokenType::THL_OTHER:
                printf("%s", text.c_str());
                break;

            default:
                printf("%s", text.c_str());
                break;
            }
        }
    };

    class THLLexer
    {
    public:
        std::map<std::string, THLTokenType> KEYWORDS_MAP = {
            {"funct", THLTokenType::THL_KEYWORD_1},
            {"var", THLTokenType::THL_KEYWORD_1},
            {"const", THLTokenType::THL_KEYWORD_1},
            {"self", THLTokenType::THL_KEYWORD_1},
            {"sizeof", THLTokenType::THL_KEYWORD_1},
            {"variadic", THLTokenType::THL_KEYWORD_1},
            {"struct", THLTokenType::THL_KEYWORD_1},
            {"null", THLTokenType::THL_KEYWORD_1},
            {"import", THLTokenType::THL_KEYWORD_1},
            {"true", THLTokenType::THL_KEYWORD_1},
            {"false", THLTokenType::THL_KEYWORD_1},
            {"module", THLTokenType::THL_KEYWORD_1},
            {"global", THLTokenType::THL_KEYWORD_1},
            {"public", THLTokenType::THL_KEYWORD_1},
            {"private", THLTokenType::THL_KEYWORD_1},

            {"return", THLTokenType::THL_KEYWORD_2},
            {"if", THLTokenType::THL_KEYWORD_2},
            {"else", THLTokenType::THL_KEYWORD_2},
            {"while", THLTokenType::THL_KEYWORD_2},
            {"continue", THLTokenType::THL_KEYWORD_2},
            {"break", THLTokenType::THL_KEYWORD_2},
            {"defer", THLTokenType::THL_KEYWORD_2}};

        THLLexer() {}

        std::vector<THLToken> lex(std::string code)
        {
            auto it = code.begin();
            std::vector<THLToken> res;
            std::string acc; // For accumulator

#define get_() *it
#define it_end() (it == code.end())
#define it_end_stop()     \
    if (it == code.end()) \
    break

            while (it != code.end())
            {
                if (get_() == '/' && (it + 1) != code.end())
                {
                    if (*(it + 1) == '/')
                    {
                        while (get_() != '\n')
                        {
                            it_end_stop();
                            acc.push_back(get_());
                            it++;
                        }

                        res.push_back(THLToken(THLTokenType::THL_COMMENT, acc));
                        acc.clear();
                        continue;
                    }
                }

                if (get_() == '"' || get_() == '\'')
                {
                    auto quote = get_();
                    acc.push_back(quote);
                    it++;
                    while (!it_end())
                    {
                        if (get_() == quote)
                            break;

                        if ((it + 1) == code.end()) {
                            acc.push_back(get_());
                            res.push_back(THLToken(THLTokenType::THL_STRING, acc));
                            return res;
                        }

                        acc.push_back(get_());
                        it++;
                    }

                    if (!it_end()) {
                        acc.push_back(quote);
                        it++;
                    }

                    res.push_back(THLToken(THLTokenType::THL_STRING, acc));
                    acc.clear();
                    continue;
                }
                else if (isalpha(get_()) || get_() == '_')
                {
                    while ((isalnum(get_()) || get_() == '_') && !it_end())
                    {
                        acc.push_back(get_());
                        it++;
                        it_end_stop();
                    }

                    if (KEYWORDS_MAP.find(acc) != KEYWORDS_MAP.end())
                    {
                        res.push_back(THLToken(KEYWORDS_MAP[acc], acc));
                    }
                    else
                    {
                        res.push_back(THLToken(THLTokenType::THL_IDENTIFIER, acc));
                    }

                    acc.clear();
                    continue;
                }
                else if (isdigit(get_()))
                {
                    while ((isdigit(get_()) || get_() == '_' || get_() == '.' || get_() == 'x' || get_() == 'b' || get_() == 'o') && !it_end())
                    {
                        acc.push_back(get_());
                        it++;
                        it_end_stop();
                    }

                    res.push_back(THLToken(THLTokenType::THL_NUMBER, acc));
                    acc.clear();
                    continue;
                }
                else if (bsc::isBlankChar(get_()) || isspace(get_()) || get_() == '\n' || get_() == '\t')
                {
                    res.push_back(THLToken(THLTokenType::THL_WHITESPACE, std::string(1, get_())));
                    it++;
                    continue;
                }
                else
                {
                    res.push_back(THLToken(THLTokenType::THL_OTHER, std::string(1, get_())));
                    it++;
                    continue;
                }
            }

            return res;
        }
    };

    template <typename _Lambda>
    void skipWhitespaces(
        std::vector<eliz::THLToken>::iterator &it, _Lambda mapper = [](std::vector<eliz::THLToken>::iterator &_it)
                                                   { it++; })
    {
        while (it->type == THLTokenType::THL_WHITESPACE)
        {
            mapper(it);
            it++;
        }
    }

    void printHL(std::string code)
    {
        THLLexer lexer;
        auto tokens = lexer.lex(code);

        for (auto it = tokens.begin(); it != tokens.end(); it++)
        {
            if ((it + 1) != tokens.end())
            {
                if ((it + 1)->text == "(" && it->type == THLTokenType::THL_IDENTIFIER)
                {
                    _PRINTCOLORED(it->text.c_str(), _YELLOW);
                    continue;
                }

                if (it->text == "@") {
                    _PRINTCOLORED(it->text.c_str(), _GREEN);
                    _PRINTCOLORED((it + 1)->text.c_str(), _GREEN);
                    it++;
                    continue;
                }

                if (it->text == "struct")
                {
                    it->print();
                    it++;
                    skipWhitespaces(it, [](std::vector<eliz::THLToken>::iterator &__it)
                                    { __it->print(); });

                    if (it->type == THLTokenType::THL_IDENTIFIER) {
                        _PRINTCOLORED(it->text.c_str(), _GREEN);
                        continue;
                    }
                }

                if (it->text == "module")
                {
                    it->print();
                    it++;
                    skipWhitespaces(it, [](std::vector<eliz::THLToken>::iterator &__it)
                                    { __it->print(); });
                    _PRINTCOLORED(it->text.c_str(), _GREEN);
                    continue;
                }

                if (it->type == THLTokenType::THL_IDENTIFIER && (it + 1)->text == ":" && (it + 2 != tokens.end()))
                {
                    if ((it + 2)->text == ":")
                    {
                        _PRINTCOLORED(it->text.c_str(), _GREEN);
                        continue;
                    }
                }
            }
            it->print();
        }
#undef get_
#undef it_end
#undef it_end_stop
    }
}