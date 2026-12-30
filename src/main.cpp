#include <llvm/Config/llvm-config.h>

#include <nlohmann/json.hpp> // nlohmann/json 3.12.0
#include <toml++/toml.hpp>   // toml++ 3.5.2

#include <algorithm>
#include <filesystem>
#include <format>
#include <iostream>
#include <ranges>
#include <vector>

#include "lexer/Lexer.h"
#include "support/Console.h"
#include "support/String.h"
#include "support/Diagnostic.h"
#include "support/File.h"

eliz::Diagnostics diags;

int print_help(std::string_view command = "") {
    std::map<std::string_view, std::string_view> commands{
        {"build", "Build the file into an execiutable"},
        {"run", "Build and run the file"},
    };

    if (command.empty()) {
        for (const auto &[cmd, desc] : commands) {
            std::println("{}: {}", cmd, desc);
        }
    } else {
        auto it = commands.find(command);
        if (it != commands.end())
            eliz::console::print(std::format("{}: {}\n", it->first, it->second));
        else {
            diags.error(std::format("Cannot get help for unknown command: '{}'", command));
            return 1;
        }
    }

    return 0;
}

int handle_args(int argc, char *argv[]) {

    if (argc == 1) {
        std::cout << "The Eliz compiler\nPowered by LLVM " << LLVM_VERSION_STRING << '\n';
        return 0;
    }
    struct {
        bool help = false;
    } flags;
    std::vector<std::string_view> args;
    enum { Build, Unknown } command = Unknown;
    std::string command_str;

    std::vector<std::string_view> command_args;

    for (int i = 1; i < argc; i++) {
        args.push_back(argv[i]);
    }

    for (auto i = args.begin(); i != args.end(); i++) {
        auto arg = eliz::to_lower(*i);
        if (arg.starts_with("--")) {
            arg = arg.substr(2); // skips the "--"
            if (arg == "help") {
                flags.help = true;
            } else {
                diags.warning(std::format("Unknown flag '--{}'", arg));
            }
        } else {

            if (command == Unknown) {
                command_str = arg;
                if (arg == "build") {
                    command = Build;
                    continue;
                } else {
                    break;
                }
            } else {
                command_args.push_back(*i);
            }
        }
    };

    if (flags.help) {
        return print_help(command_str);
    }

    switch (command) {
        case Build: {
            if (command_args.empty()) {
                diags.error("File not specified");
                return 1;
            }
            const std::filesystem::path buildFile = command_args[0];
            if (!std::filesystem::exists(buildFile)) {
                diags.error(std::format("No such file: '{}'", buildFile.string()));
                return 1;
            }

            auto file_contents = eliz::read_file(buildFile);
            std::println("{}\n", file_contents);

            // compilation process or whatever
            const std::string file_name = buildFile.string(); // tokens point into it, so it must outlive them
            eliz::Lexer lexer(file_contents, file_name, diags);
            auto tokens = lexer.tokenise();
            std::for_each(tokens.begin(), tokens.end(), [&](eliz::Token t) {
                eliz::console::print(std::format("Tk ({}:{}:{}): {}     [{}]\n", t.location.file, t.location.line, t.location.column, t.text, eliz::to_string(t.kind)), eliz::Colour::Blue);
            });
            break;
        }

        case Unknown:
        default: {
            if (command_str.empty()) {
                diags.error("No valid command given (try 'eliz --help')");
                return 1;
            }

            diags.error(std::format("Unknown command: '{}'", command_str));
            return 1;
        }
    }

    return 0;
}

int main(int argc, char *argv[]) {

    const auto ret = handle_args(argc, argv);

    return ret;
}
