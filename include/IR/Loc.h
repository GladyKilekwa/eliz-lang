#pragma once

#include <string>
#include <stdint.h>

namespace eliz
{
    namespace IR
    {
        class Loc
        {
        public:
            fs::path path;
            uint64_t line_start;
            uint64_t line_end;
            uint64_t col_start;
            uint64_t col_end;

            Loc(
                fs::path path = "<file>",
                uint64_t line_start = 1,
                uint64_t line_end = 1,
                uint64_t col_start = 0,
                uint64_t col_end = 1) : path(path),
                                        line_start(line_start),
                                        line_end(line_end),
                                        col_start(col_start),
                                        col_end(col_end) {}

            auto toString() -> std::string
            {
                return path.string() + ":" + std::to_string(line_start) + ":" + std::to_string(col_start);
            }
        };
    } // namespace IR
} // namespace eliz
