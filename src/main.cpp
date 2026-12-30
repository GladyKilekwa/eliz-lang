#include <llvm/Config/llvm-config.h>

#include <nlohmann/json.hpp> // nlohmann/json 3.12.0
#include <toml++/toml.hpp>   // toml++ 3.5.2

#include <algorithm>
#include <filesystem>
#include <format>
#include <iostream>
#include <ranges>
#include <span>
#include <vector>

#include "driver/Driver.h"
#include "driver/Options.h"
#include "lexer/Lexer.h"
#include "support/Console.h"
#include "support/Diagnostic.h"
#include "support/File.h"
#include "support/String.h"



int main(int argc, char *argv[]) {
    eliz::Diagnostics diags;

    std::span<char *const> args{argv, std::size_t(argc)};
    auto options = eliz::parse_options(args.subspan(1), diags);

    if (!options) return 1;

    return eliz::run(*options, diags);
}
