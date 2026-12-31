#include "driver/Options.h"
#include "support/Console.h"
#include "support/String.h"
#include <filesystem>
#include <iostream>
#include <llvm/Config/llvm-config.h>
#include <map>
#include <print>

namespace eliz {
    std::optional<Options> parse_options(std::span<char *const> args, Diagnostics &diags) {
        Options options;

        struct {
            bool help = false;
            bool version = false;
        } flags;
        std::string command_str;

        for (auto i = args.begin(); i != args.end(); i++) {
            auto arg = eliz::to_lower(*i);
            auto source_arg = *i;
            if (arg.starts_with("--")) {
                arg = arg.substr(2); // skips the "--"
                if (arg == "help") {
                    flags.help = true;
                } else if (arg == "version") {
                    flags.version = true;
                } else if (arg == "dump-tokens") {
                    options.dump_tokens = true;
                } else if (arg == "dump-ast") {
                    options.dump_ast = true;
                } else if (arg == "lib-path") {
                    if (std::next(i) == args.end()) {
                        diags.error("missing-value", "--lib-path needs a folder after it");
                        return std::nullopt;
                    }
                    ++i;
                    options.library_paths.push_back(*i);
                } else if (arg == "no-prelude") {
                    options.prelude = false;
                } else if (arg == "lib") {
                    options.library = true;
                } else if (arg == "ascii") {
                    console::force_ascii(); // right away: warnings about later flags are drawn too
                } else if (arg == "") {
                    // Program args
                    options.program_args.insert(options.program_args.end(), std::next(i), args.end());
                    break;
                } else {
                    diags.warning("unknown-flag", std::format("Unknown flag '{}'", source_arg));
                }
            } else if (arg.starts_with("-")) {
                // something here

                diags.warning("unknown-flag", std::format("Unknown flag '{}'", source_arg));
            } else {

                if (options.command == Command::None) {
                    command_str = arg;
                    if (arg == "build") {
                        options.command = Command::Build;
                        continue;
                    } else if (arg == "run") {
                        options.command = Command::Run;
                    } else if (arg == "new") {
                        options.command = Command::New;
                    } else if (arg == "init") {
                        options.command = Command::Init;
                    } else if (arg == "help") {
                        options.command = Command::Help;
                    } else {
                        diags.error("unknown-command", std::format("Unknown command: '{}'", source_arg));
                        return std::nullopt;
                    }
                } else {
                    options.inputs.push_back(*i);
                }
            }
        };

        if (options.command == Command::Help && !options.inputs.empty()) {
            options.help_topic = options.inputs[0];
        }

        if (flags.help) {
            options.command = Command::Help;
            options.help_topic = command_str;
        }

        if (flags.version) {
            options.command = Command::Version;
        }

        return options;
    }

    int print_help(std::string_view command, Diagnostics &diags) {
        std::map<std::string_view, std::string_view> commands{
            {"build", "Build the file into an execiutable"},
            {"run", "Build and run the file"},
            {"new", "Create a package in a new folder: eliz new <name> [--lib]"},
            {"init", "Make the current folder a package [--lib]"},
            {"help", "Show help for a command"}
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
                diags.error("unknown-command", std::format("Cannot get help for unknown command: '{}'", command));
                return 1;
            }
        }

        return 0;
    }
} // namespace eliz
