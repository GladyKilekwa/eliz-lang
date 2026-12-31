#pragma once

#include "support/Diagnostic.h"
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace eliz {
    enum class Command { None, Build, Run, New, Init, Format, Lsp, Help, Version };

    struct Options {
        Command command = Command::None;
        std::string help_topic;          // eliz --help build
        std::vector<std::string> inputs; // the .elz files
        std::string output;              // -o
        std::vector<std::string> program_args; // eliz run main.elz -- these
        bool library = false;            // eliz new --lib
        bool check_only = false;         // eliz fmt --check: say what isn't formatted, change nothing
        std::vector<std::string> library_paths; // --lib-path <dir>: more places for imports such as "esl/io"
        bool prelude = true;             // off with --no-prelude, or prelude = false in eliz.toml
        bool dump_tokens = false;
        bool dump_ast = false;
        bool dump_ir = false;            // print the LLVM IR before it's compiled
        unsigned optimise = 0;           // -O0 to -O3; -O and --release are -O2
    };

    // nullopt means the arguments were wrong and diags already says why
    std::optional<Options> parse_options(std::span<char *const> args, Diagnostics &diags);
    int print_help(std::string_view command, Diagnostics &diags);
} // namespace eliz
