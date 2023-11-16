#include <iostream>
#include <sstream>
#include <string>
#include <iterator>
#include <iomanip>
#include <optional>
#include <bits/stdc++.h>
#include "./include/basic.hpp"

#include "./include/fmt.h"

std::string formatCode(std::string code)
{
    eliz::THLLexer lex;
    auto ts = lex.lex(code);

#define STOP_IF_END()   \
    if (it == ts.end()) \
    break
    for (auto it = ts.begin(); it != ts.end(); it++)
    {
        if (it->text == "funct")
        {
            it++;
            STOP_IF_END();

            while (it->type == eliz::THLTokenType::THL_WHITESPACE)
            {
                ts.erase(it);
                STOP_IF_END();
            }
        }

        if (it->text == "var")
        {
            it++;
            STOP_IF_END();

            while (it->type == eliz::THLTokenType::THL_WHITESPACE)
            {
                ts.erase(it);
                STOP_IF_END();
            }

            ts.insert(it, eliz::THLToken(eliz::THLTokenType::THL_WHITESPACE, " "));
            STOP_IF_END();
        }

        if (it->text == "import")
        {
            it++;
            STOP_IF_END();

            while (it->type == eliz::THLTokenType::THL_WHITESPACE)
            {
                ts.erase(it);
                STOP_IF_END();
            }

            ts.insert(it, eliz::THLToken(eliz::THLTokenType::THL_WHITESPACE, " "));
            STOP_IF_END();
        }

        if (it->text == "(")
        {
            it++;
            STOP_IF_END();

            while (it->type == eliz::THLTokenType::THL_WHITESPACE)
            {
                ts.erase(it);
                STOP_IF_END();
            }
            STOP_IF_END();
        }

        if (it->text == "@")
        {
            it++;
            STOP_IF_END();

            while (it->type == eliz::THLTokenType::THL_WHITESPACE)
            {
                ts.erase(it);
                STOP_IF_END();
            }
            STOP_IF_END();
        }
    }

    std::string ss;
    std::for_each(ts.begin(), ts.end(), [&](eliz::THLToken &t)
                  { ss.append(t.text); });

    return ss;
}

int main(int argc, char **argv)
{
    auto opt = bsc::readF(argv[1]);
    if (!opt.has_value())
        return 1;

    auto code = opt.value();
    std::string out = formatCode(code);
    std::ofstream(argv[1]) << out;

    return 0;
}