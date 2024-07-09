#pragma once

#include <string>
#include <cstdint>
#include "Eliz.h"

namespace eliz
{
    class Loc {
    public:
        fs::path path;
        uint64_t line_start;
        uint64_t line_end;
        uint64_t col_start;
        uint64_t col_end;

        Loc(
            fs::path path = "<file>",
            uint64_t line_start = 0,
            uint64_t col_start = 0,
            uint64_t line_end = 0,
            uint64_t col_end = 0
        ) : path(path),
            line_start(line_start),
            line_end(line_end),
            col_start(col_start),
            col_end(col_end)
        {}

        inline auto toString() -> std::string {
            return path.generic_string() + ":" + std::to_string(line_start) + ":" + std::to_string(col_start);
        }

        inline auto isDefault() -> bool {
            return path == "<file>" && line_start == 0 && line_end == 0 && col_start == 0 && col_end == 0;
        }
    };
} // namespace eliz
