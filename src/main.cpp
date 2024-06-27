#ifndef __INCLUDE_FILES__
#define __INCLUDE_FILES__

/* C++ standard library */
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <unordered_map>
#include <chrono>
#include <exception>
#include <iterator>
#include <algorithm>
#include <memory>
#include <optional>
#include <iomanip>
#include <optional>
#include <variant>
#include <numeric>
#include <sstream>
#include <tuple>
#include <cstdlib>
#include <cstdio>
#include <cstdint>
#include <cmath>
#include <cctype>

/* System utilities */
#include <unistd.h>
#include <sys/types.h>
#include <sys/unistd.h>

#include "../include/Eliz.h"

/* LLVM library */
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Type.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/PassManager.h>
#include <llvm/IR/LegacyPassManager.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/APFloat.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/Host.h>
#include <llvm/Target/TargetMachine.h>
#include <llvm/Target/TargetOptions.h>
#include <llvm/Transforms/InstCombine/InstCombine.h>
#include <llvm/Transforms/Scalar/GVN.h>

/* Eliz */
#include "../include/Loc.h"
#include "../include/Fmt.h"
#include "../include/Exception.h"
#include "../include/Module.h"

#endif // __INCLUDES_FILES__
#include "../include/Eliz.h"

// HYCO-CORP
// ELIZ-LANG
// Made by Glady a.k.a "Gkcrafting"
// Hyco-corp/GK-FOUNDATION 2022-2023
// September 2022
// Copyright (C) 2023 Hyco-corp

int    global_argc = 0;
char **global_argv = nullptr;

namespace eliz
{
    const std::string VERSION = "0.0.9";

    std::string format_code(std::string code)
    {
        // TODO
        return code;
    }

    void format_file(fs::path path)
    {
        auto f = bsc::readF(path.string());
        if (!f.has_value())
        {
            Exception(ExceptionType::UnhandledException, ExceptionKind::Error, "Could not format because the specified file was not found").log();
            return;
        }
        auto content = f.value();
        content = format_code(content);
        std::ofstream(path.string()) << content;
    }

    // void dump_ast(ast::Program *tree = ast::ast, std::string output = "")
    // {
    //     std::string path = (output.empty() ? tree->position.file : output) + ".json";

    //     auto json_tree = tree->toJSON();

    //     std::ofstream(path) << bsc::JSON::format(json_tree.toString()) << "\n";
    // }
}

inline std::string wstr_to_str(std::basic_string<wchar_t> ws) {
    return std::string(ws.begin(), ws.end());
}

std::map<std::pair<std::string, std::string>, std::string> CL_OPTIONS{
    {{"--help", "-h"}, "Display help informations"},
    {{"--output <file>", "-o <file>"}, "Compile the output into <file>"},
    {{"--all-ext", "-aext"}, "Ignore the warning when the file extension does not end with '.elz', '.melz' or '.eliz'"},
    {{"--dump-ast", ""}, "Print the AST of a Program in JSON-like format"},
    {{"-asm", ""}, "Compile the Program to Assembly"},
    {{"-obj", ""}, "Compile the Program to object code"},
    {{"-llvm", ""}, "Compile the Program to LLVM IR"}};

std::map<std::string, std::string> CL_CMD{
    {"build", "Build a module/file or a package (usage: eliz build <package-directory>)"},
    {"run", "Run a module/file or a package (usage: eliz run <package-directory>)"},
    {"new", "Create a new eliz package (usage: eliz new <package-name>)"},
    {"fmt", "Format a file (usage: eliz fmt <file>)"},
    {"dump", "Dump the content of a file with Eliz syntax highlighting (usage: eliz dump <file> [line] [line-end])"}};

std::string get_usage()
{
    std::string usage_ = "Tip: To run an eliz Program, type: eliz run <input>\n\n"
                         "<...>     : required parameter\n"
                         "[...]     : optional parameter\n"
                         "[a] | [b] : [a] or [b]\n\n"
                         "Available flags:\n";

    std::stringstream usgss;
    for (auto opt : CL_OPTIONS)
    {
        usgss << "  " << opt.first.first << (opt.first.second != "" ? " | " : "") << opt.first.second << " : " << opt.second << "\n";
    }

    usgss << "\nAvailable commands:\n";
    for (auto cmd : CL_CMD)
    {
        usgss << "  " << cmd.first << " : " << cmd.second << "\n";
    }
    usage_ += usgss.str();

    return usage_;
}

/**
 * @brief Convert a `char**` to std::vector<std::string>
 *
 * @param argc
 * @param argv
 * @return std::vector<std::string>
 */
std::vector<std::string> argv_to_vec(int argc, char *argv[])
{
    std::vector<std::string> res;
    for (int i = 1; i < argc; i++)
    {
        res.push_back(std::string(argv[i]));
    }

    return res;
}

void show_intro()
{
    std::cout << "Welcome to Eliz!" << std::endl;
    std::cout << "// TODO" << std::endl;
}


int handle_args(std::vector<std::string> argv)
{
    const std::string compiler_path = (global_argv != nullptr ? global_argv[0] : "eliz");
    
    eliz::CompilationOutputType output_file_type{eliz::CompilationOutputType::Executable};

    std::vector<std::string> links;

    fs::path input_path;
    fs::path output_path;

    eliz::Module* mod = nullptr;
    eliz::Package* pack = nullptr;

    enum
    {
        BUILD,
        RUN,
        NONE
    } execution_type = NONE;
    bool ALLOW_ALL_EXT = false;
    bool DUMP_AST = false;

    for (auto it = argv.begin(); it != argv.end(); it++)
    {
        auto next = [&]() { return (it + 1 != argv.end()); };
        std::string arg = *it;

        if (arg == "--help" || arg == "-h")
        {
            if (!next()) {
                std::cout << get_usage();
                return 0;
            }

            std::string command = *++it;
            if (CL_CMD.find(command) == CL_CMD.end())
            {
                eliz::Exception(
                    eliz::ExceptionType::UnhandledException,
                    eliz::ExceptionKind::Error,
                    "Cannot provide help about inexisting command: `" + command + "`"
                ).log();
                return 1;
            }
            std::cout << command << ": " << CL_CMD[command] << "\n";
            return 0;
        }
        else if (arg == "build")
        {
            if (!next()) {
                input_path = "."; // Defaulting to the current directory
            } else {
                input_path = *++it;
            }

            execution_type = BUILD;
            continue;
        }
        else if (arg == "run")
        {
            if (!next()) {
                input_path = "."; // Defaulting to the current directory
            } else {
                input_path = *++it;
            }

            execution_type = RUN;
            continue;
        }
        else if (arg == "new")
        {
            std::string project_name;
            std::string project_type;

            if (it + 1 == argv.end())
            {
                eliz::Exception(eliz::ExceptionType::UnhandledException, eliz::ExceptionKind::Error, "Project type not specified").log();
                return 1;
            }
            else
            {
                auto s = *++it;
                if (s == "mod") project_type = "module";
                else if (s == "pkg") project_type = "package";
                else
                {
                    eliz::Exception(
                        eliz::ExceptionType::UnhandledException,
                        eliz::ExceptionKind::Error,
                        "Unknown project type: '" + s + "' (only `mod` and `pkg` are valid)"
                    ).log();
                    return 1;
                }
            }

            if (!next())
            {
                eliz::Exception(eliz::ExceptionType::UnhandledException, eliz::ExceptionKind::Error, project_type + " name not specified").log();
                return 1;
            }

            project_name = *++it;

            if (fs::is_directory(project_name) && project_type == "package")
            {
                char user_ans;
                do
                {
                    std::cout << "The directory '" << project_name << "' already exists.\nDo you want to create the package anyway? [y/n]: ";
                    std::cin >> user_ans;

                    if (tolower(user_ans) == 'n')
                    {
                        std::cout << "Operation canceled." << std::endl;
                        return (EXIT_SUCCESS);
                    }

                    std::cout << std::endl;
                    std::cin.clear();
                } while (!std::cin.fail() && tolower(user_ans) != 'y' && tolower(user_ans) != 'n');
            }
            else if (fs::exists(project_name + ".elz") && project_type == "module")
            {

                char user_ans;
                do
                {
                    std::cout << "The file '" << project_name << "' already exists.\nDo you want to create the module anyway? [y/n]: ";
                    std::cin >> user_ans;

                    if (tolower(user_ans) == 'n')
                    {
                        std::cout << "Operation canceled." << std::endl;
                        return (EXIT_SUCCESS);
                    }

                    std::cout << std::endl;
                    std::cin.clear();
                } while (!std::cin.fail() && tolower(user_ans) != 'y' && tolower(user_ans) != 'n');
            }

            if (std::find_if(project_name.begin(), project_name.end(), [](auto c)
                             { return !std::isalnum(c) && c != '_'; }) != project_name.end())
            {
                eliz::Exception(eliz::ExceptionType::UnhandledException, eliz::ExceptionKind::Error, "Invalid " + project_type + " name: '" + project_name + "' (only letters, numbers and underscores are allowed)").log();
                return EXIT_FAILURE;
            }

            auto cstart = std::chrono::system_clock::now();

            std::cout << "Creating the " << project_type << " '" << project_name << "'...\n";

            if (project_type == "module")
                eliz::Module::create(project_name);
            else if (project_type == "package")
                eliz::Package::create(project_name, true);

            auto cend = std::chrono::system_clock::now();

            std::cout << "\nThe " << project_type << " '" << project_name << "' has been created successfully! ";
            _PRINTCOLORED(("(" + std::to_string(std::chrono::duration<double>(cend - cstart).count()) + "s)").c_str(), _GRAY);
            std::cout << std::endl;

            return EXIT_SUCCESS;
        }
        else if (arg == "fmt")
        {
            if (!next())
            {
                eliz::Exception(eliz::ExceptionType::UnhandledException, eliz::ExceptionKind::Error, "Missing file to format").log();
                return EXIT_FAILURE;
            }

            fs::path file = *++it;
            eliz::format_file(file);

            return EXIT_SUCCESS;
        }
        else if (arg == "dump")
        {
            if (!next())
            {
                eliz::Exception(eliz::ExceptionType::UnhandledException, eliz::ExceptionKind::Error, "Missing file to dump").log();
                return EXIT_FAILURE;
            }

            fs::path filename = *++it;
            uint64_t line = 0;

            if (next())
            {
                try
                {
                    line = std::stoi(*++it);
                }
                catch (std::invalid_argument &e)
                {
                    eliz::Exception(
                        eliz::ExceptionType::UnhandledException,
                        eliz::ExceptionKind::Error,
                        "Invalid line number: `" + *it + "`"
                    ).log();
                }
            }


            if (!fs::is_regular_file(filename))
            {
                eliz::Exception(eliz::ExceptionType::UnhandledException, eliz::ExceptionKind::Error, "File '" + filename.generic_string() + "' not found or unreadable").log();
                return EXIT_FAILURE;
            }

            std::fstream f(filename);

            if (line > 0)
            {
                std::string s;
                bsc::gotoLine(f, line);

                std::getline(f, s);
                std::cout << "\n";
                eliz::printHL(s);
                std::cout << "\n";
            }
            else {
                eliz::printHL(bsc::readF(filename).value());
            }

            std::cout << std::endl;

            return EXIT_SUCCESS;
        }
        else if (bsc::toLower(arg) == "-asm") {
            output_file_type = eliz::CompilationOutputType::AssemblyFile;
            continue;
        }
        else if (bsc::toLower(arg) == "-obj") {
            output_file_type = eliz::CompilationOutputType::ObjectFile;
            continue;
        }
        else if (bsc::toLower(arg) == "-llvm") {
            output_file_type = eliz::CompilationOutputType::LLVMIR;
            continue;
        }
        else if (arg == "-v" || arg == "--version")
        {
            std::cout
                << "Eliz v" << eliz::VERSION << " (Compiled at " << __TIMESTAMP__ << ")\n"
                << "Current platform: " << "<todo>" << "\n\n"
                << "Written by Glady Kilekwa in C++, using LLVM as the backend.\n\n"
                << "Run `" << compiler_path << " --help` or `" << compiler_path << " --intro` to get started!" << std::endl;
            return 0;
        }
        else if (arg == "-o" || arg == "--output")
        {
            if (!next())
            {
                eliz::Exception(eliz::ExceptionType::UnhandledException, eliz::ExceptionKind::Error, "Missing arguments for '" + arg + "'").log();
                break;
            }

            output_path = *++it;

            if (!output_path.has_filename())
            {
                eliz::Exception(
                    eliz::ExceptionType::UnhandledException,
                    eliz::ExceptionKind::Error,
                    "`" + output_path.generic_string() + "` is not a valid output file path"
                ).log();

                return -1;
            }

            continue;
        }
        else if (arg == "-l" || arg == "--link")
        {
            if (!next())
            {
                eliz::Exception(eliz::ExceptionType::UnhandledException, eliz::ExceptionKind::Error, "Missing arguments for '" + arg + "'").log();
                break;
            }

            links.push_back(*++it);
            continue;
        }
        else if (arg == "--intro")
        {
            show_intro();
            return EXIT_SUCCESS;
        }
        else if (arg == "--all-ext" || arg == "-aext")
        {
            ALLOW_ALL_EXT = true;
        }
        else if (arg == "--dump-ast")
        {
            DUMP_AST = true;
        }
        else
        {
            eliz::Exception(eliz::ExceptionType::UnhandledException, eliz::ExceptionKind::Error, "Unknown command line argument '" + arg + "'").log();
            continue;
        }
    }

    if (execution_type == NONE)
        return 0;

    DEBUG << std::endl;
    DEBUG << "[DEBUG] Input file: " << input_path << "\n";
    DEBUG << "[DEBUG] Output file: " << output_path << "\n";


    if (!fs::exists(input_path)) {
        eliz::Exception(
            eliz::ExceptionType::UnhandledException,
            eliz::ExceptionKind::Error,
            "No such file or directory: `" + input_path.generic_string() + "`"
        ).log();
        return EXIT_FAILURE;
    }

    if (output_path.empty()) {
        output_path = input_path.stem();
    }

    // Timer handling
    std::chrono::time_point<std::chrono::system_clock> compile_start;
    std::chrono::time_point<std::chrono::system_clock> compile_end;
    std::chrono::duration<double> compile_time;

    int status = 0;

    auto start_chrono = [&]() {
        compile_start = std::chrono::system_clock::now();
    };
    auto end_chrono = [&]() {
        compile_end = std::chrono::system_clock::now();
        compile_time = compile_end - compile_start;
    };

    // Handle regular file modules (i.e. main.elz, my_module.elz)
    if (fs::is_regular_file(input_path)) {
        const std::string file_ext = input_path.extension().generic_string();
        
        // File extension checking
        if (
            !ALLOW_ALL_EXT &&
            // Valid file extensions
            file_ext != ".elz" && file_ext != ".eliz" && file_ext != ".melz"
        ) {
            std::string ch;
            std::cout << "The file " << input_path.filename() << " extension (" << fs::path(input_path).extension() << ") is not a valid Eliz extension\n";
            do
            {
                std::cout << "Do you want to execute it anyway? [y/n]: ";

                std::getline(std::cin, ch);
                ch = bsc::toLower(ch);
                std::cin.clear();
            } while (ch != "y" && ch != "n" && ch != "yes" && ch != "no");

            if (ch != "y" && ch != "yes")
            {
                std::cout << "Operation canceled.\n";
                return 0;
            }
        }

        start_chrono();

        mod = eliz::Module::open(input_path);

        if (!mod) {
            std::cerr << "[main.cpp: Module::open] Oops! We are not supposed to be here!!\n";
            exit(1);
        }

        std::cout << '\n';
        _PRINTCOLORED("> Building ", _GREEN);
        std::cout << mod->toString() << "\n";

        status = mod->compile(
            output_path,
            output_file_type
        );
    } else if (fs::is_directory(input_path)) {
        pack = eliz::Package::open(input_path);

        if (!pack) {
            eliz::Exception(
                eliz::ExceptionType::UnhandledException,
                eliz::ExceptionKind::Error,
                "Failed to open the directory as an Eliz package"
            ).log();

            return EXIT_FAILURE;
        }

        start_chrono();

        std::cout << '\n';
        _PRINTCOLORED("> Building ", _GREEN);
        std::cout << pack->toString() << "\n";

        status = pack->compile(output_file_type);
    }

//     if (DUMP_AST)
//         eliz::dump_ast();

// #ifdef __ELIZ_WINDOWS__
//     eliz::ELLVM = new eliz::ElizLLVM(wstr_to_str(fs::path(input_path)));
// #else
//     eliz::ELLVM = new eliz::ElizLLVM(fs::path(input_path));
// #endif

//     DEBUG << "\nGenerated LLVM-IR:\n\n";
//     eliz::ELLVM->produceOutput(mod->getAST(), output_path, output_file_type, links);

    DEBUG << "\nThat's it!\n";

    end_chrono();

    if ((!mod && !pack) || status != 0) {
        _PRINTCOLORED("> Build failed.\n", _RED);
        return EXIT_FAILURE;
    }

    _PRINTCOLORED("> Build successful.", _GREEN);
    _PRINTCOLORED(("(" + std::to_string(compile_time.count()) + "s)\n").c_str(), _GRAY);

    if (execution_type == RUN)
    {
        if (output_file_type != eliz::CompilationOutputType::Executable) {
            eliz::Exception(
                eliz::ExceptionType::UnhandledException,
                eliz::ExceptionKind::Error,
                "The generated output file is not an executable, therefore cannot be run"
            ).log();
            return EXIT_FAILURE;
        }

        _PRINTCOLORED("Running ", _GREEN);
        
        if (mod)
            std::cout << mod->toString() << "\n";
        else if (pack)
            std::cout << pack->toString() << "\n";

        // const int errcode = system(("./" + eliz::ELLVM->outputFile.string()).c_str());

        _PRINTCOLORED(("\nProcess finished with exit code: " + std::to_string(WEXITSTATUS(status)) + "\n").c_str(), (WEXITSTATUS(status) != 0 ? _RED : _GREEN));

        if (WEXITSTATUS(status) == 160)
            _PRINTCOLORED(
                "[!] Looks like the program panicked!\n"
                "    Try to fix the code in the indicated file.\n"
                "    If it does not help, consider finding some help online!\n\n", _YELLOW);

        else if (WEXITSTATUS(status) == 139)
            _PRINTCOLORED(
                "[!] A segmentation fault occured!\n"
                "    A SIGSEGV (a.k.a Segmentation fault) is a system error that occur\n"
                "    when trying to access an invalid block of memory.\n"
                "    This error usually happens when dereferencing invalid pointers.\n\n", _YELLOW);

    }

    return 0;
}

std::chrono::time_point<std::chrono::system_clock> chstart = std::chrono::system_clock::now();

int _cli_debug_mode()
{
    std::cout << "Enter package dir: ";

    std::string dir;
    std::getline(std::cin, dir);

    eliz::Package *pk = eliz::Package::open(dir);
    if (!pk)
    {
        std::cout << "Error when opening the Package\n";
        return 1;
    }
    std::cout
        << "Name: " << pk->getName() << "\n"
        << "Version: " << pk->getVersion() << "\n"
        << "Build mode: " << (int) pk->getBuildMode() << "\n"
        << "Output file: " << pk->getOutputFile() << "\n";

    dir.clear();
    do
    {
        std::cout << "$>  ";
        std::getline(std::cin, dir);

        if (dir == "modcr")
        {
            std::cout << "Create a module in `" << pk->getName() << "`: ";
            std::getline(std::cin, dir);
            pk->createModule(dir);
            continue;
        }
        else if (dir == "modls")
        {
            std::cout << "List of modules in `" << pk->getName() << "`:\n";
            if (pk->getModulesList().empty())
            {
                std::cout << "-- <empty> --\n";
            }

            for (auto m : pk->getModulesList())
            {
                std::cout << "* " << m.second->getName() << " (" << m.second->getPath() << ")\n";
            }
            continue;
        }
        else if (dir == "moddel")
        {
            std::cout << "Delete a module in `" << pk->getName() << "`: ";
            std::getline(std::cin, dir);

            pk->deleteModule(dir);
        }
        else if (dir.empty())
            break;
        else
        {
            std::cout << "Unknown debug command: `" << dir << "`\n";
            continue;
        }
    } while (true);
    return 0;
}

int main(int argc, char *argv[])
{
    global_argc = argc;
    global_argv = argv;

    /* For windows console encoding */
#ifdef __ELIZ_WINDOWS__
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    /* ---------------------------- */

    if (argc <= 1)
    {
        std::cout << get_usage();
        return 0;
    }

    if (strcmp(argv[1], "_enter_debug_mode") == 0)
        return _cli_debug_mode();

    std::vector<std::string> argvec = argv_to_vec(argc, argv);
    int res = handle_args(argvec);

    // delete eliz::ast::ast;
    // delete eliz::ELLVM;

    std::chrono::time_point<std::chrono::system_clock> chend = std::chrono::system_clock::now();
    std::chrono::duration<double> elapsed_sec = chend - chstart;

    DEBUG << "Elapsed time: " << elapsed_sec.count() << "s\n";

    return res;
}