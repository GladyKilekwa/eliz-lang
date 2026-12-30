#pragma once

#include "support/Diagnostic.h"
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace eliz {
    struct LinkJob {
        std::vector<std::filesystem::path> objects;
        std::filesystem::path output;
        std::vector<std::string> libraries; // -lm, -lc, ...
    };

    std::optional<std::filesystem::path> find_linker();
    int link(const LinkJob &job, Diagnostics &diags);
    int run_program(const std::filesystem::path &program, std::span<const std::string> args); // returns the program's exit code
} // namespace eliz
