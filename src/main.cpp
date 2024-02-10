#ifndef __INCLUDES_FILES__
#define __INCLUDES_FILES__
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
#include <cctype>
#include <optional>
#include <iomanip>
#include <cmath>
#include <cstdint>
#include <optional>
#include <variant>
#include <numeric>
#include <sstream>

#include <stdlib.h>
#include <stdio.h>
#include <sys/unistd.h>

// #define DEBUG_MODE //! DISABLE OR ENABLE LOGS
#define STR (std::string)

std::stringstream __canceled_output;

#ifdef DEBUG_MODE
#define DEBUG std::clog
#else
#define DEBUG __canceled_output
#endif

#if defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || defined(__NT__)
#define __ELIZ_WINDOWS__
#include <windows.h>
#include <filesystem>
namespace FS = std::filesystem;

// #define _RUN_EXEC(s) WinExec(s, SW_NORMAL)
#else
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <experimental/filesystem>
namespace FS = std::experimental::filesystem;

// #define _RUN_EXEC(s)
#endif

std::map<FS::path, std::string> OPENED_FILES;

#ifndef WEXITSTATUS
#define WEXITSTATUS(e) (((e) & 0xC0000000) == 0)
#endif

#include "../include/basic.hpp" // By HYCO-CORP

// #include "../include/Eliz.h"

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

/* The different files depends of
    the one above them
*/
#include "../include/Fmt.h"
#include "../include/Exception.h"
#include "../include/Lexer.h"
#include "../include/AST.h"
#include "../include/Parser.h"
#include "../include/Module.h"
#include "../include/ElizLLVM.h"
#include "../include/Codegen.h"

#include "../include/transpilers/transpiler.h"
#include "../include/transpilers/cc.h"
#include "../include/transpilers/cpp.h"
#include "../include/transpilers/js.h"

#endif // __INCLUDES_FILES__

// HYCO-CORP
// ELIZ-LANG
// Made by Glady a.k.a "Gkcrafting"
// Hyco-corp/GK-FOUNDATION 2022-2023
// September 2022
// Copyright (C) 2023 Hyco-corp

int global_argc;
char **global_argv;

namespace eliz
{
    const std::string VERSION = "0.0.8";

    uint64_t repr_width = 0;

    std::string repr_args(std::vector<expr *> args);
    std::string repr_cmpd(std::vector<stmt *> args);
    std::string repr_args(std::vector<std::string> args);

    std::string repr_(stmt *s)
    {
#define GETW std::setw(repr_width * 3) << ""

        std::stringstream res;
        if (!s)
            return "<null>";

        res << "[" << s->position.file << " | line " << s->position.line << " | col " << s->position.start << "]\n";

        switch (s->tag)
        {
        case stmt::NUMERIC_LITERAL_EXPR:
            res << GETW << ("NUMERIC LITERAL: " + std::to_string(bsc::getDerivedFromBase<stmt, numeric_literal_expr>(s)->value));
            break;
        case stmt::IDENTIFIER_EXPR:
            res << GETW << ("IDENTIFIER EXPR: " + bsc::getDerivedFromBase<stmt, identifier_expr>(s)->symbol);
            break;
        case stmt::STRING_LITERAL_EXPR:
            res << GETW << ("STRING LITERAL: \"" + bsc::getDerivedFromBase<stmt, string_literal_expr>(s)->value + "\"");
            break;
        case stmt::BINARY_EXPR:
            res << GETW << "BINARY EXPR (Operator: " + bsc::getDerivedFromBase<stmt, binary_expr>(s)->op.value + ") {\n";
            repr_width++;
            res << GETW << "LHS: " << repr_(bsc::getDerivedFromBase<stmt, binary_expr>(s)->lhs)
                << GETW << "RHS: " << repr_(bsc::getDerivedFromBase<stmt, binary_expr>(s)->rhs);
            repr_width--;
            res << GETW << "}";
            break;
        case stmt::VAR_DECL_STMT:
            res << std::boolalpha;
            res << GETW << "VAR DECL {\n";
            repr_width++;
            res << GETW << "NAME: " << bsc::getDerivedFromBase<stmt, var_decl_stmt>(s)->identifier << "\n"
                << GETW << "VALUE: " << (bsc::getDerivedFromBase<stmt, var_decl_stmt>(s)->value != nullptr ? repr_(bsc::getDerivedFromBase<stmt, var_decl_stmt>(s)->value) + "\n" : "UNDEFINED\n")
                << GETW << "TYPE: " << typeToStr(bsc::getDerivedFromBase<stmt, var_decl_stmt>(s)->var_type) << "\n"
                << GETW << "CONSTANT: " << bsc::getDerivedFromBase<stmt, var_decl_stmt>(s)->is_constant << "\n"
                << GETW << "GLOBAL: " << bsc::getDerivedFromBase<stmt, var_decl_stmt>(s)->is_global << "\n";
            repr_width--;
            res << GETW << "}";
            break;

        case stmt::FUNC_DEF_STMT:
            res << GETW << "FUNCTION DEFINITION {\n";
            repr_width++;
            res << GETW << "SYMBOL: " << bsc::getDerivedFromBase<stmt, func_def_stmt>(s)->proto->symbol->toString() << "\n"
                << GETW << "RETURN TYPE: " << (bsc::getDerivedFromBase<stmt, func_def_stmt>(s)->proto->ret_type != nullptr ? (typeToStr(bsc::getDerivedFromBase<stmt, func_def_stmt>(s)->proto->ret_type) + "\n") : "UNDEFINED\n")
                << GETW << "BODY: {\n";

            repr_width++;
            for (stmt *&t : bsc::getDerivedFromBase<stmt, func_def_stmt>(s)->body)
            {
                res << repr_(t) << ",\n";
            }
            repr_width--;
            res << GETW << "}\n";
            repr_width--;
            res << GETW << "}";
            break;

        case stmt::CALL_EXPR:
            res << GETW << "CALL EXPRESSION {\n";
            repr_width++;
            res << GETW << "CALLER: " << repr_(bsc::getDerivedFromBase<stmt, call_expr>(s)->caller) << "\n"
                << GETW << "ARGS: {\n";
            repr_width++;
            std::for_each(bsc::getDerivedFromBase<stmt, call_expr>(s)->args.begin(), bsc::getDerivedFromBase<stmt, call_expr>(s)->args.end(), [&](auto e)
                          { res << repr_(e) << ",\n"; });
            repr_width--;
            res << GETW << "}\n";
            repr_width--;
            res << GETW << "}";
            break;

        case stmt::RETURN_STMT:
            res << GETW << "RETURN STMT {\n";
            repr_width++;
            res << GETW << "RETURN VALUE: " << repr_(bsc::getDerivedFromBase<stmt, return_stmt>(s)->value) << "\n";
            repr_width--;
            res << GETW << "}";
            break;

        case stmt::IMPORT_STMT:
            res << GETW << "IMPORT STMT {\n";
            repr_width++;
            res << GETW << "PATH: " << bsc::getDerivedFromBase<stmt, import_stmt>(s)->path << "\n";
            repr_width--;
            res << GETW << "}";
            break;

        default:
            res << GETW << "<no-ast-representation> (" << (int)s->tag << ")";
            break;
        }

        return res.str();
    }

    std::string repr_args(std::vector<expr *> args)
    {
        std::string res;
        for (auto a = args.begin(); a != args.end(); a++)
        {
            res += repr_(*a) + (a != (args.end() - 1) ? "," : "");
        }
        return res;
    }

    std::string repr_cmpd(std::vector<stmt *> args)
    {
        std::string res;
        for (auto a = args.begin(); a != args.end(); a++)
        {
            res += repr_(*a) + (a != (args.end() - 1) ? ",\n" : "");
        }
        return res;
    }

    std::string repr_args(std::vector<std::string> args)
    {
        std::string res;
        for (auto a = args.begin(); a != args.end(); a++)
        {
            res += *a + (a != (args.end() - 1) ? "," : "");
        }
        return res;
    }

    // A cross-platform way to run an executable
    // by Glady Kilekwa using the Windows API
    // and standard C++
    int cpRun(){
#ifdef __ELIZ_WINDOWS__
    // TODO
#endif
    }

    uint64_t node_str_offset = 0;
    std::string ast_node_to_string(stmt *node)
    {
        std::stringstream ss;

        switch (node->tag)
        {
        case stmt::NUMERIC_LITERAL_EXPR:
            ss << (bsc::getDerivedFromBase<stmt, numeric_literal_expr>(node)->is_fp
                       ? std::to_string(bsc::getDerivedFromBase<stmt, numeric_literal_expr>(node)->value)
                       : std::to_string((int)std::round(bsc::getDerivedFromBase<stmt, numeric_literal_expr>(node)->value)));
            break;

        case stmt::FUNC_DEF_STMT:
        {
            auto fn = bsc::getDerivedFromBase<stmt, func_def_stmt>(node);
            ss << (fn->proto->variadic ? "variadic " : "") << "funct @" << eliz::typeToStr(fn->proto->ret_type) << " " << fn->proto->symbol->toString() << "() {\n";
            node_str_offset++;
            for (stmt *s : fn->body)
            {
                if (s == nullptr)
                    continue;
                ss << std::setw(node_str_offset * 4) << "" << ast_node_to_string(s) << "\n";
            }
            node_str_offset--;
            ss << "}\n";
        }
        break;

        case stmt::STRING_LITERAL_EXPR:
            ss << "\"" << bsc::getDerivedFromBase<stmt, string_literal_expr>(node)->value << "\"";
            break;

        case stmt::VAR_DECL_STMT:
            ss << (bsc::getDerivedFromBase<stmt, var_decl_stmt>(node)->is_constant ? "const @" : "var @")
               << typeToStr(bsc::getDerivedFromBase<stmt, var_decl_stmt>(node)->var_type) << " "
               << bsc::getDerivedFromBase<stmt, var_decl_stmt>(node)->identifier << " = "
               << ast_node_to_string(bsc::getDerivedFromBase<stmt, var_decl_stmt>(node)->value) << ";";
            break;
        default:
            ss << "<unexpected>";
            break;
        }

        return ss.str();
    }

    std::string format_code(std::string code)
    {
        std::stringstream out;
        token_list tokens;
        auto lex = Lexer(code, "<FMT>");
        lex.scan(tokens);
        auto pars = Parser(tokens, "<FMT>");
        auto tree = pars.produce_ast();

        for (auto s : tree->body)
        {
            out << ast_node_to_string(s);
        }

        return out.str();
    }

    void format_file(FS::path path)
    {
        auto f = bsc::readF(path.string());
        if (!f.has_value())
        {
            eliz::Exception(eliz::ExceptionType::UNHANDLED_EXCEPTION, false, "Could not format because the specified file was not found").log();
            return;
        }
        auto content = f.value();
        content = format_code(content);
        std::ofstream(path.string()) << content;
    }

    void dump_ast(program *tree = ast, std::string output = "")
    {
        std::string path = (output.empty() ? tree->position.file : output) + ".AST";
        bsc::writeF(path, "", bsc::OVERRIDE);

        for (stmt *s : tree->body)
        {
            if (s == nullptr)
                continue;

            bsc::writeF(path, repr_(s) + "\n\n", bsc::APPEND);
        }
    }

    std::string trans_to(FS::path file, transpilers::TranspType lang = transpilers::TranspType::CC_TRANSP) {
        Module mod (file.string(), file);
        mod.compile();

        transpilers::CCBuilder cb;
        cb.build(mod.getAST());

        return cb.getStr();
    }
}

std::string wstr_to_str(std::basic_string<wchar_t> ws)
{
    std::string s(ws.begin(), ws.end());
    return s;
}

std::map<std::pair<std::string, std::string>, std::string> CL_OPTIONS{
    {{"--help", "-h"}, "Display help informations"},
    {{"--output <file>", "-o <file>"}, "Compile the output into <file>"},
    {{"--all-ext", "-aext"}, "Ignore the warning when the file extension does not end with '.elz', '.melz' or '.eliz'"},
    {{"--dump-ast", ""}, "Print the AST of a program in JSON-like format"},
    {{"-ASM", ""}, "Compile the program to Assembly"},
    {{"-OBJ", ""}, "Compile the program to object code"},
    {{"-LLVM", ""}, "Compile the program to LLVM IR"}};

std::map<std::string, std::string> CL_CMD{
    {"build", "Build a module/file or a package (usage: eliz build <package-directory>)"},
    {"run", "Run a module/file or a package (usage: eliz run <package-directory>)"},
    {"new", "Create a new eliz package (usage: eliz new <package-name>)"},
    {"fmt", "Format a file (usage: eliz fmt <file>)"},
    {"dump", "Dump the content of a file with Eliz syntax highlighting (usage: eliz dump <file> [line] [line-end])"}};

std::string get_usage()
{
    std::string usage_ = "Tip: To run an eliz program, type: eliz run <input>\n\n"
                         "<...>     : required parameter\n"
                         "[...]     : optional parameter\n"
                         "[a] | [b] : [a] or [b]\n\n"
                         "Available options:\n";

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
 * @brief Convert a `char *argv[]` to std::vector<std::string>
 *
 * @param argc
 * @param argv
 * @return std::vector<std::string>
 */
std::vector<std::string> argv_to_vec(int argc, char *argv[])
{
    std::vector<std::string> res;
    for (int i = 1; i < argc; i++) {
        res.push_back(std::string(argv[i]));
    }

    return res;
}

void show_intro()
{
    std::cout << "Welcome to Eliz!" << std::endl;
    std::cout << "// TODO" << std::endl;
}

/**
 * @brief
 *
 * @param argv
 * @return std::map<std::string>
 */
int handle_argv(std::vector<std::string> argv)
{
    const std::string compiler_path = (global_argv != nullptr ? global_argv[0] : "eliz");
    std::string output_file;
    eliz::ElizLLVM::OutputFileType output_file_type{eliz::ElizLLVM::OutputFileType::EXECUTABLE_FILE};
    std::string input_file;
    std::vector<std::string> links;
    enum
    {
        BUILD,
        RUN,
        NONE
    } execution_type = NONE;
    bool ALLOW_ALL_EXT = false;
    bool DUMP_AST = false;

    auto logBuild = [&](std::string header, std::string file, bool ellipsis = true)
    {
        _PRINTCOLORED(header.c_str(), _GREEN);
        std::cout << " " << file << (ellipsis ? "..." : "") << "\n";
    };

    for (std::vector<std::string>::iterator it = argv.begin(); it != argv.end(); it++)
    {
#define NEXT_EXISTS() (it + 1 != argv.end())
        std::string arg = *it;

        if (arg == "--help" || arg == "-h")
        {
            if (!NEXT_EXISTS())
            {
                std::cout << get_usage();
                return 0;
            }

            std::string command = *++it;
            if (CL_CMD.find(command) == CL_CMD.end())
            {
                eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "Cannot provide help about inexisting command: '" + command + "'").log();
                return 1;
            }
            std::cout << command << ": " << CL_CMD[command] << "\n";
            return 0;
        }
        else if (arg == "build")
        {
            if (!NEXT_EXISTS())
            {
                input_file = "."; // Defaulting to the current directory
                break;
            }

            input_file = *++it;
            execution_type = BUILD;
            logBuild("Building", input_file);
            continue;
        }
        else if (arg == "run")
        {
            if (!NEXT_EXISTS())
            {
                input_file = "."; // Defaulting to the current directory
                break;
            }

            input_file = *++it;
            execution_type = RUN;
            logBuild("Building", input_file);
            continue;
        }
        else if (arg == "transpile") {
            // $ eliz transpile main.elz
            if (!NEXT_EXISTS())
            {
                eliz::Exception(eliz::ExceptionType::UNHANDLED_EXCEPTION, false, "Expected a file to transpile").log();
                return EXIT_FAILURE;
            }

            input_file = *++it;
            logBuild("Transpiling", input_file);

            auto tcode = eliz::trans_to(input_file);
            DEBUG << "-- TRANSPILED C CODE --\n" << tcode << "\n-------------------------------\n";
            std::ofstream(FS::path(input_file).replace_extension("c").string()) << tcode << "\n";
            continue;
        }
        else if (arg == "new")
        {
            std::string project_name;
            eliz::ProjectType project_type;

            if (it + 1 == argv.end())
            {
                eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "Project type not specified").log();
                return 1;
            }
            else
            {
                auto s = *++it;
                if (s == "mod")
                    project_type = eliz::ProjectType::MODULE_PROJ;
                else if (s == "pkg")
                    project_type = eliz::ProjectType::PKG_PROJ;
                else if (s == "lib")
                    project_type = eliz::ProjectType::LIB_PROJ;
                else
                {
                    eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "Unknown project type: '" + s + "' (only `mod`, `pkg` and `lib` are valid)").log();
                    return 1;
                }
            }

            if (it + 1 == argv.end())
            {
                eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, eliz::projTypeToStr(project_type) + " name not specified").log();
                return 1;
            }
            project_name = *++it;
            if (FS::is_directory(project_name) && project_type != eliz::ProjectType::MODULE_PROJ)
            {
                char user_ans;
                do
                {
                    std::cout << "The directory '" << project_name << "' already exists.\nDo you want to create the " + eliz::projTypeToStr(project_type) + " anyway? [y/n]: ";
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
            else if (FS::exists(project_name + ".elz") && project_type == eliz::ProjectType::MODULE_PROJ)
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
                             { return !std::isalnum(c); }) != project_name.end())
            {
                eliz::Exception(eliz::ExceptionType::UNHANDLED_EXCEPTION, false, "Invalid " + eliz::projTypeToStr(project_type) + " name: '" + project_name + "' (only letters and numbers are allowed)").log();
                return EXIT_FAILURE;
            }

            auto cstart = std::chrono::system_clock::now();

            std::cout << "Creating the " << eliz::projTypeToStr(project_type) << " '" << project_name << "'...\n\n";

            switch (project_type)
            {
            case eliz::ProjectType::MODULE_PROJ:
                eliz::Module::create(project_name);
                break;

            case eliz::ProjectType::PKG_PROJ:
                eliz::Package::create(project_name, true);
                break;
            }

            auto cend = std::chrono::system_clock::now();

            std::cout << "\nThe " << eliz::projTypeToStr(project_type) << " '" << project_name << "' has been created successfully! ";
            _PRINTCOLORED(("(" + std::to_string(std::chrono::duration<double>(cend - cstart).count()) + "s)").c_str(), _GRAY);
            std::cout << std::endl;

            return EXIT_SUCCESS;
        }
        else if (arg == "fmt")
        {
            if (!NEXT_EXISTS())
            {
                eliz::Exception(eliz::ExceptionType::UNHANDLED_EXCEPTION, false, "Missing file to format").log();
                return (EXIT_FAILURE);
            }

            FS::path file = *++it;
            eliz::format_file(file);

            return (EXIT_SUCCESS);
        }
        else if (arg == "dump")
        {
            if (!NEXT_EXISTS())
            {
                eliz::Exception(eliz::ExceptionType::UNHANDLED_EXCEPTION, false, "Missing file to dump").log();
                return (EXIT_FAILURE);
            }

            std::string filename = *++it;
            uint64_t line = 0;

            if (NEXT_EXISTS())
            {
                try
                {
                    line = std::stoi(*++it);
                }
                catch (std::invalid_argument &e)
                {
                    eliz::Exception(eliz::ExceptionType::UNHANDLED_EXCEPTION, false, "Incorrect line number: " + *it).log();
                }
            }

            if (!FS::is_regular_file(FS::path(filename)))
            {
                eliz::Exception(eliz::ExceptionType::UNHANDLED_EXCEPTION, false, "File '" + filename + "' not found or unreadable").log();
                return (EXIT_FAILURE);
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
            else
                eliz::printHL(
                    std::string(
                        // The two next lines reads the file named `filename`
                        std::istreambuf_iterator<char>(f),
                        std::istreambuf_iterator<char>()));

            std::cout << std::endl;

            return (EXIT_SUCCESS);
        }
        else if (bsc::toLower(arg) == "-asm")
        {
            output_file_type = eliz::ElizLLVM::OutputFileType::ASM_FILE;
        }
        else if (bsc::toLower(arg) == "-obj")
        {
            output_file_type = eliz::ElizLLVM::OutputFileType::OBJECT_CODE;
        }
        else if (bsc::toLower(arg) == "-llvm")
        {
            output_file_type = eliz::ElizLLVM::OutputFileType::LLVM_IR;
        }
        else if (arg == "-v" || arg == "--version")
        {
            std::cout
                << "Eliz v" << eliz::VERSION << " (Compiled at " << __TIMESTAMP__ << ")\n"
                << "Current platform: " << eliz::ElizLLVM::getSysTargetTriple() << "\n\n"
                << "Written by Glady Kilekwa in C++, using LLVM as the backend.\n\n"
                << "Run `" << compiler_path << " --help` or `" << compiler_path << " --intro` to get started!" << std::endl;
            return 0;
        }
        else if (arg == "-o" || arg == "--output")
        {
            if (!NEXT_EXISTS())
            {
                eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "Missing arguments for '" + arg + "'").log();
                break;
            }
            output_file = *++it;

            if (FS::path(output_file).filename().empty())
            {
                eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "'" + output_file + "' is not a valid file path").log();
                return EXIT_FAILURE;
            }
            continue;
        }
        else if (arg == "-l" || arg == "--link")
        {
            if (!NEXT_EXISTS())
            {
                eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "Missing arguments for '" + arg + "'").log();
                break;
            }
            links.push_back(*++it);
            continue;
        }
        else if (arg == "--intro")
        {
            show_intro();
            return 0;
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
            eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "Unknown command line argument '" + arg + "'").log();
            continue;
        }
    }

    DEBUG << std::endl;
    DEBUG << "[DEBUG] Input file: " << input_file << "\n";
    DEBUG << "[DEBUG] Output file: " << output_file << "\n";

    if (!FS::is_regular_file(input_file) && !input_file.empty())
    {
        eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "File '" + input_file + "' does not exist").log();
        return EXIT_FAILURE;
    }

    if (FS::path(input_file) == FS::path(output_file) && !input_file.empty() && !output_file.empty())
    {
        eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "The input file (" + FS::path(input_file).string() + ") and the output file (" + FS::path(output_file).string() + ") are the same").log();
        return EXIT_FAILURE;
    }

    auto VALID_EXT = std::vector<std::string>({".elz", ".melz", ".eliz"});

    if (!ALLOW_ALL_EXT && !input_file.empty() && std::find(VALID_EXT.begin(), VALID_EXT.end(), FS::path(input_file).extension()) == VALID_EXT.end())
    {
        std::string ch;
        std::cout << "The file '" << input_file << "' extension (" << FS::path(input_file).extension() << ") is not a valid Eliz program extension\n";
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

    if (execution_type != NONE)
    {
        std::chrono::time_point<std::chrono::system_clock> compile_start = std::chrono::system_clock::now();
        // eliz::compile(input_file);

        FS::path fspath{input_file};

        eliz::Module *mod = new eliz::Module(fspath.stem().string(), fspath);
        mod->compile();

        if (DUMP_AST)
            eliz::dump_ast();

#ifdef __ELIZ_WINDOWS__
        eliz::ELLVM = new eliz::ElizLLVM(wstr_to_str(FS::path(input_file)));
#else
        eliz::ELLVM = new eliz::ElizLLVM(FS::path(input_file));
#endif

        DEBUG << "\nGenerated LLVM-IR:\n\n";
        eliz::ELLVM->produceOutput(mod->getAST(), output_file, output_file_type, links);
        DEBUG << "That's it!\n";

        std::chrono::time_point<std::chrono::system_clock> compile_end = std::chrono::system_clock::now();
        std::chrono::duration<double> compile_time = compile_end - compile_start;

        if (eliz::ELLVM->outputFile.empty())
        {
            eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "Could not create the output").log();
            return EXIT_FAILURE;
        }

        _PRINTCOLORED("Build finished ", _GREEN);
        _PRINTCOLORED(("(" + std::to_string(compile_time.count()) + "s)\n").c_str(), _GRAY);

        if (execution_type == RUN)
        {
            if (output_file_type != eliz::ElizLLVM::OutputFileType::EXECUTABLE_FILE)
            {
                eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "The generated output file is not an executable, therefore cannot be run").log();
                return 0;
            }

            _PRINTCOLORED("Running", _GREEN);
            std::cout << " " << eliz::ELLVM->outputFile << " (module `" << mod->getName() << "`)\n";

            const int errcode = system(("./" + eliz::ELLVM->outputFile).c_str());

            _PRINTCOLORED(("\nProcess finished with exit code: " + std::to_string(WEXITSTATUS(errcode)) + "\n").c_str(), (
                                                                                                                             WEXITSTATUS(errcode) != 0 ? _RED : _GREEN));

            if (WEXITSTATUS(errcode) == 160)
            {
                _PRINTCOLORED("[!] Looks like the program panicked!\n    Try to fix the code in the indicated file.\n    If it does not help, consider finding some help online!\n\n", _YELLOW);
            }
            else if (WEXITSTATUS(errcode) == 139)
            {
                _PRINTCOLORED("[!] A segmentation fault occured!\n    A SIGSEGV (a.k.a Segmentation fault) is a system error that occur\n    when trying to access an invalid block of memory.\n    This error usually happens when dereferencing invalid pointers.\n\n", _YELLOW);
            }
        }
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
        << "Build mode: " << pk->getBuildMode() << "\n"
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
    {
        return _cli_debug_mode();
    }

    std::vector<std::string> argvec = argv_to_vec(argc, argv);
    int res = handle_argv(argvec);

    delete eliz::ast;
    delete eliz::ELLVM;

    std::chrono::time_point<std::chrono::system_clock> chend = std::chrono::system_clock::now();
    std::chrono::duration<double> elapsed_sec = chend - chstart;

    DEBUG << "Elapsed time: " << elapsed_sec.count() << "s\n";

    return res;
}