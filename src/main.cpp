#ifndef __INCLUDES_FILES__
#define __INCLUDES_FILES__
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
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
#include <stdlib.h>
#include <stdio.h>
#include <sys/unistd.h>

// #define DEBUG_MODE

#ifdef DEBUG_MODE
    #define DEBUG std::cout
#else
    #define DEBUG std::ostringstream()
#endif

#if defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || defined(__NT__)
    #include <windows.h>
    #include <filesystem>
    namespace FS = std::filesystem;
#else
    #include <experimental/filesystem>
    namespace FS = std::experimental::filesystem;
#endif

#include "../include/basic.hpp" // By HYCO-CORP

#include "../include/eliz.h"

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

#include "../include/exception.h"
#include "../include/lexer.h"
#include "../include/ast.h"
#include "../include/parser.h"
#include "../include/ElizLLVM.h"
#include "../include/codegen.h"

#endif // !__INCLUDES_FILES__

#define OUTPUT_EXT ".outl"
#define FLAG_SYMBOL '-'

// HYCO-CORP
// ELIZ-LANG
// Made by Glady a.k.a "Gkcrafting"
// Hyco-corp/GK-FOUNDATION 2022-2023
// September 2022
// Copyright (C) 2023 Hyco-corp

namespace eliz
{
    const std::string VERSION = "0.0.3";
    std::string repr_args(std::vector<expr *> args);
    std::string repr_cmpd(std::vector<stmt *> args);
    std::string repr_args(std::vector<std::string> args);
    std::string repr_(stmt *s)
    {
        std::string res;
        if (s == nullptr || !s)
        {
            return "NULLPTR";
        }
        switch (s->tag)
        {
        case stmt::NUMERIC_LITERAL_EXPR:
            return (
                "NUMERIC LITERAL: " + std::to_string(bsc::getDerivedFromBase<stmt, numeric_literal_expr>(s)->value) + "\n");
            break;
        case stmt::IDENTIFIER_EXPR:
            return (
                "IDENTIFIER EXPR: " + bsc::getDerivedFromBase<stmt, identifier_expr>(s)->symbol + "\n");
            break;
        case stmt::STRING_LITERAL_EXPR:
            return (
                "STRING LITERAL: \"" + bsc::getDerivedFromBase<stmt, string_literal_expr>(s)->value + "\" \n");
            break;
        case stmt::BINARY_EXPR:
            res = "  BINARY EXPR (Operator: " + bsc::getDerivedFromBase<stmt, binary_expr>(s)->op.value + ")\n}\n";
            DEBUG << "{\n"
                      << "  " << repr_(bsc::getDerivedFromBase<stmt, binary_expr>(s)->lhs)
                      << "  " << repr_(bsc::getDerivedFromBase<stmt, binary_expr>(s)->rhs);
            return res;
            // return repr_(new stmt(*bsc::getDerivedFromBase<expr, binary_expr>(bsc::getDerivedFromBase<stmt, expr>(s))->lhs)) + bsc::getDerivedFromBase<expr, binary_expr>(bsc::getDerivedFromBase<stmt, expr>(s))->op.value + repr_(new stmt(*bsc::getDerivedFromBase<expr, binary_expr>(bsc::getDerivedFromBase<stmt, expr>(s))->rhs));
            break;
        case stmt::VAR_DECL_STMT:
            res = "  VAR DECL\n}\n";
            DEBUG << std::boolalpha;
            DEBUG << "{\n"
                      << "  NAME: " << bsc::getDerivedFromBase<stmt, var_decl_stmt>(s)->identifier << "\n"
                      << "  VALUE: " << (bsc::getDerivedFromBase<stmt, var_decl_stmt>(s)->value != nullptr ? repr_(bsc::getDerivedFromBase<stmt, var_decl_stmt>(s)->value) : "UNDEFINED\n")
                      << "  TYPE: " << typeToStr(bsc::getDerivedFromBase<stmt, var_decl_stmt>(s)->var_type) << "\n"
                      << "  CONSTANT: " << bsc::getDerivedFromBase<stmt, var_decl_stmt>(s)->is_constant << "\n"
                      << "  GLOBAL: " << bsc::getDerivedFromBase<stmt, var_decl_stmt>(s)->is_global << "\n";
            return res;
        case stmt::FUNC_DEF_STMT:
            res = "  FUNC DEF\n}\n";
            DEBUG << "{\n"
                      << "  NAME: " << stmtToStr(bsc::getDerivedFromBase<stmt, func_def_stmt>(s)->proto->symbol) << "\n"
                      << "  RET TYPE: " << (bsc::getDerivedFromBase<stmt, func_def_stmt>(s)->proto->ret_type != nullptr ? (typeToStr(bsc::getDerivedFromBase<stmt, func_def_stmt>(s)->proto->ret_type) + "\n") : "UNDEFINED\n")
                      << "  BODY: " << repr_cmpd(bsc::getDerivedFromBase<stmt, func_def_stmt>(s)->body) << "\n";
            return res;
        case stmt::FUNC_PROTO_STMT:
            res = "  FUNC PROTO\n}\n";
            DEBUG << "{\n"
                      << "  NAME: " << stmtToStr(bsc::getDerivedFromBase<stmt, func_proto_stmt>(s)->symbol) << "\n"
                      << "  RET TYPE: " << (bsc::getDerivedFromBase<stmt, func_proto_stmt>(s)->ret_type != nullptr ? (typeToStr(bsc::getDerivedFromBase<stmt, func_proto_stmt>(s)->ret_type) + "\n") : "UNDEFINED\n")
                      << "\n";
            return res;
        case stmt::IF_STMT:
            res = "  IF STMT\n}\n";
            DEBUG << "{\n"
                      << "  CONDITION: " << repr_(bsc::getDerivedFromBase<stmt, if_stmt>(s)->condition) << "\n"
                      << "  BODY: " << repr_(bsc::getDerivedFromBase<stmt, if_stmt>(s)->body) << "\n";
            return res;
        case stmt::ASSIGN_EXPR:
            res = "  ASSIGNMENT EXPR\n}\n";
            DEBUG << "{\n"
                      << "  ASSIGNE: " << repr_(bsc::getDerivedFromBase<stmt, assign_expr>(s)->assigne) << "\n"
                      << "  VALUE: " << repr_(bsc::getDerivedFromBase<stmt, assign_expr>(s)->value) << "\n"
                      << "  OP: " << bsc::getDerivedFromBase<stmt, assign_expr>(s)->op.value << "\n";
            return res;
        case stmt::MEMBER_EXPR:
            res = "  MEMBER EXPR\n}\n";
            DEBUG << "{\n"
                      << "  OBJECT: " << repr_(bsc::getDerivedFromBase<stmt, member_expr>(s)->object) << "\n"
                      << "  PROPERTY: " << repr_(bsc::getDerivedFromBase<stmt, member_expr>(s)->prop) << "\n";
            return res;
        case stmt::CALL_EXPR:
            res = "  CALL EXPR\n}\n";
            DEBUG << "{\n"
                      << "  CALLER: " << repr_(bsc::getDerivedFromBase<stmt, call_expr>(s)->caller) << "\n"
                      << "  ARGS: {" << repr_args(bsc::getDerivedFromBase<stmt, call_expr>(s)->args) << "}\n";
            return res;
        case stmt::UNARY_EXPR:
            res = "  UNARY EXPR\n}\n";
            DEBUG << "{\n"
                      << "  VALUE: " << repr_(bsc::getDerivedFromBase<stmt, unary_expr>(s)->rhs) << "\n"
                      << "  OP: " << bsc::getDerivedFromBase<stmt, unary_expr>(s)->op.value << "\n";
            return res;
        case stmt::BOOL_LITERAL_EXPR:
            return (
                "BOOLEAN LITERAL: " + std::to_string(bsc::getDerivedFromBase<stmt, bool_literal_expr>(s)->value) + "\n");
            break;
        case stmt::STRUCT_DECL_STMT:
            res = "  STRUCT DECLARATION\n}\n";
            DEBUG << "{\n";
            DEBUG << "  TYPES:\n";
            for (auto p : bsc::getDerivedFromBase<stmt, struct_decl_stmt>(s)->types)
            {
                DEBUG << "\t " << p.first << "(" << typeToStr(p.second) << ")\n";
            }
            DEBUG << "  NAME: " << bsc::getDerivedFromBase<stmt, struct_decl_stmt>(s)->name << "\n";
            return res;
        case stmt::RETURN_STMT:
            res = "  RETURN STMT\n}\n";
            DEBUG << "{\n"
                      << "  VALUE: " << (bsc::getDerivedFromBase<stmt, return_stmt>(s)->value == nullptr ? "<none>" : repr_(bsc::getDerivedFromBase<stmt, return_stmt>(s)->value)) << "\n";
            return res;
        case stmt::INIT_LIST_EXPR:
            res = "  INIT LIST EXPR\n}\n";
            DEBUG << "{\n"
                      << "  VALUES: {" << repr_args(bsc::getDerivedFromBase<stmt, init_list_expr>(s)->values) << "}\n";
            return res;
        case stmt::SUBSCRIPT_EXPR:
            res = "  SUBSCRIPT EXPR\n}\n";
            DEBUG << "{\n"
                      << "  OBJECT: " << repr_(bsc::getDerivedFromBase<stmt, subscript_expr>(s)->object) << "\n"
                      << "  INDEX: " << repr_(bsc::getDerivedFromBase<stmt, subscript_expr>(s)->index) << "\n";
            return res;
        case stmt::ALIAS_STMT:
            res = "  ALIAS STMT\n}\n";
            DEBUG << "{\n"
                      << "  ALIAS: " << (bsc::getDerivedFromBase<stmt, alias_stmt>(s)->identifier) << "\n"
                      << "  TYPE: " << typeToStr(bsc::getDerivedFromBase<stmt, alias_stmt>(s)->type) << "\n";
            return res;
        case stmt::SCOPE_RES_EXPR:
            res = "  SCOPRE RESOLUTION\n}\n";
            DEBUG << "{\n"
                      << "  LEFT: " << repr_(bsc::getDerivedFromBase<stmt, scope_resolution>(s)->lhs) << "\n"
                      << "  RIGHT: " << repr_(bsc::getDerivedFromBase<stmt, scope_resolution>(s)->rhs) << "\n";
            return res;
        case stmt::STRUCT_LITERAL_EXPR:
            res = "  STRUCT LITERAL\n}\n";
            DEBUG << "{\n"
                  << "  FIELDS: {\n";
            for(auto p: bsc::getDerivedFromBase<stmt, struct_literal_expr>(s)->fields)
            {
                DEBUG << "   " << p.first << ": " << repr_(p.second) << "\n";
            }
            DEBUG      << "  }\n";
            return res;

        default:
            DEBUG << "No available repr_().\n";
            return "";
            break;
        }
    }

    std::string repr_args(std::vector<expr *> args)
    {
        std::string res{""};
        for (auto a = args.begin(); a != args.end(); a++)
        {
            res += repr_(*a) + (a != (args.end() - 1) ? "," : "");
        }
        return res;
    }

    std::string repr_cmpd(std::vector<stmt *> args)
    {
        std::string res{""};
        for (auto a = args.begin(); a != args.end(); a++)
        {
            res += repr_(*a) + (a != (args.end() - 1) ? "," : "");
        }
        return res;
    }

    std::string repr_args(std::vector<std::string> args)
    {
        std::string res{""};
        for (auto a = args.begin(); a != args.end(); a++)
        {
            res += *a + (a != (args.end() - 1) ? "," : "");
        }
        return res;
    }

    int compile(std::string file)
    {
        eliz::debug("------- COMPILE METHOD --------");
        std::string code;

        // eliz::binary_exp b(new eliz::literal_exp(eliz::token(CONSTANT, "5")), eliz::token(OPERATOR, "+", "PLUS"), new eliz::literal_exp(eliz::token(CONSTANT, "12")));
        // std::cout << (static_cast<literal_exp *>(b.left))->value.value << std::endl;

        // eliz::binary_expr bin((new eliz::token(OPERATOR, "+", "PLUS")),
        //                       (new literal_expr(new eliz::token(CONSTANT, "5"), NUMERIC_LIT)),
        //                       (new literal_expr(new eliz::token(CONSTANT, "12"), NUMERIC_LIT)));


        std::optional<std::string> codeOpt = bsc::readF(file);
        if(!codeOpt.has_value())
        {
            eliz::Exception(UNHANDLED_EXCEPTION, 0, ("File '" + file + "' was not found or unreadable"), file, 0, 0).log();
            return (EXIT_FAILURE);
        }

        code = codeOpt.value();

        if (code.empty() || (code.size() <= 1 && code[0] == '\0'))
        {
            eliz::Exception(UNHANDLED_EXCEPTION, 1, ("File '" + file + "' is empty"), file, 0, 0).log();
            return (EXIT_SUCCESS);
        }

        // Preprocessor prep = Preprocessor();
        // prep.preprocess(code);

        eliz::debug("--------- LEXING... ---------");
        Lexer lexer = Lexer(code, file);
        lexer.scan(lex_out);

        eliz::debug("--------- PARSING... ---------");
        Parser parser {lex_out, file};
        eliz::debug("--------- PRODUCING AST -------");
        ast = parser.produce_ast();
        eliz::debug("--------- AFTER PRODUCING AST -------");

        if (e_stack.size() > 0)
        {
            if (e_stack.contains_errors())
                e_stack.display_each_and_exit();
            else
                e_stack.display_each();
        }

        e_stack.clear();

        eliz::debug("---------- LOGGING TOKENS -----------");
        DEBUG << "PROGRAM TOKENS: " << std::endl;
        for (token_list::iterator x{lex_out.begin()}; x != lex_out.end(); x++)
        {
            DEBUG << "TYPE: " << x->type_ << "\t\tCONTENT: " << x->value << "\t\t(" << TOKEN_TYPE_TO_STRING[x->type_] << ")";
            // out_file << "TYPE: " << x->type_ << "\t\tCONTENT: " << x->value << "\t\t(" << TOKEN_TYPE_TO_STRING[x->type_] << ")";
            if (x->name != "NULL")
            {
                DEBUG << "\t\tNAME: " << x->name << "\n";
                // out_file << "\t\tNAME: " << x->name << "\n";
            }
            else
            {
                DEBUG << "\n";
                // out_file << "\n";
            }
        }
        // out_file.close();
        DEBUG << "\n\nLEXING TERMINATED. Total tokens found: " << lex_out.size() << std::endl;

        DEBUG << "PROGRAM AST:\n"
                  << std::endl;
        for (stmt *s : ast->body)
        {
            DEBUG << repr_(s) << std::endl;
        }
        DEBUG << "\n\nPARSING TERMINATED. Total nodes found: " << ast->body.size() << std::endl;

        DEBUG << "COMPILATION TERMINATED." << std::endl;
        return 0;
    }

    void repl()
    {
        std::string repl_ver = "0.0.1";
        std::string ans;
        int exit_code = 0;
        std::cout << "Eliz REPL v" << repl_ver << "\n";
    }
}

char *PATH_TYPE[]{"File", "Folder"};

void log_path_created(std::string path, int type)
{
    std::cout << PATH_TYPE[type] << " " << path << " created.\n";
}

std::string wstr_to_str(std::basic_string<wchar_t> ws)
{
    std::string s(ws.begin(), ws.end());
    return s;
}

std::map<std::pair<std::string, std::string>, std::string> CL_OPTIONS{
    {{"--help", "-h"}, "Display help informations"},
    {{"--output <file>", "-o <file>"}, "Compile the output into <file>"},
    {{"--ignore-ext", "-iext"}, "Ignore the warning when the file extension does not end with `.elz`, `.melz` or `.eliz`"},
    {{"-ASM", ""}, "Compile the program to Assembly"},
    {{"-OBJ", ""}, "Compile the program to object code"},
    {{"-LLVM", ""}, "Compile the program to LLVM IR"}};

std::map<std::string, std::string> CL_CMD{
    {"build", "Build a file or a project"},
    {"run", "Run a file or a project"},
    {"new", "Create a new eliz project"}};

std::string get_usage()
{
    std::string usage_ = "Tip: To compile a program in eliz, type 'eliz <input> -o <output>'\n\n"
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
    for(int i = 1; i < argc; i++)
    {
        res.push_back(std::string(argv[i]));
    }

    return res;
}

/**
 * @brief 
 * 
 * @param argv
 * @return std::map<std::string> 
 */
int handle_argv(std::vector<std::string> argv)
{
    std::string output_file;
    eliz::ElizLLVM::OutputFileType output_file_type{eliz::ElizLLVM::OutputFileType::EXECUTABLE_FILE};
    std::string input_file;
    std::vector<std::string> links;
    enum {
        BUILD,
        RUN,
        NONE
    } execution_type = NONE;

    auto logBuild = [&](std::string header, std::string file)
    {
        _PRINTCOLORED(header.c_str(), _GREEN);
        std::cout << " " << file << "...\n";
    };

    for(std::vector<std::string>::iterator it = argv.begin(); it != argv.end(); it++)
    {
        #define NEXT_EXISTS() (it+1 != argv.end())
        std::string arg = *it;

        if(arg == "--help" || arg == "-h")
        {
            if(!NEXT_EXISTS())
            {
                std::cout << get_usage();
                return 0;
            }

            std::string command = *++it;
            if(CL_CMD.find(command) == CL_CMD.end())
            {
                eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "Cannnot provide help about inexisting command '"+command+"'").log();
                return 1;
            }
            std::cout << command << ": " << CL_CMD[command] << "\n";
            return 0;
        }
        else if(arg == "build")
        {
            if(!NEXT_EXISTS()) {
                input_file = "."; // Defaulting to the current directory
                break;
            }

            input_file = *++it;
            if(!FS::is_regular_file(input_file)) {
                eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "File '"+input_file+"' does not exist").log();
                continue;
            }
            execution_type = BUILD;
            logBuild("Building", input_file);
            continue;
        }
        else if (arg == "run")
        {
            if(!NEXT_EXISTS()) {
                input_file = "."; // Defaulting to the current directory
                break;
            }

            input_file = *++it;
            if(!FS::is_regular_file(input_file)) {
                eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "File '"+input_file+"' does not exist").log();
                continue;
            }
            execution_type = RUN;
            logBuild("Building", input_file);
            continue;
        }
        else if (arg == "new")
        {
            std::string project_name;
            if(it+1 == argv.end()) {
                eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "Project name not specified").log();
                return 1;
            }
            project_name = *++it;
            if (FS::is_directory(project_name))
            {
                char user_ans;
                do
                {
                    std::cout << "The directory '" << project_name << "' already exists.\nDo you want to create the project anyway? [y/n]: ";
                    std::cin >> user_ans;

                    if (tolower(user_ans) == 'n')
                    {
                        std::cout << "Operation canceled." << std::endl;
                        exit(EXIT_SUCCESS);
                    }
                } while (!std::cin.fail() && tolower(user_ans) != 'y' && tolower(user_ans) != 'n');
            }

            logBuild("Creating the project", "");
            FS::create_directory(project_name);

            FS::create_directory(project_name + "/import");
            logBuild("Created", project_name + "/import");
            FS::create_directory(project_name + "/src");
            logBuild("Created", project_name + "/src");
            FS::create_directory(project_name + "/build");
            logBuild("Created", project_name + "/build");
            FS::create_directory(project_name + "/build/debug");
            logBuild("Created", project_name + "/build/debug");
            FS::create_directory(project_name + "/build/release");
            logBuild("Created", project_name + "/build/release");
            std::string proj_path_name;
#if defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || defined(__NT__)
            proj_path_name = wstr_to_str(FS::path(std::string(*it)).filename());
#else
            proj_path_name = FS::path(std::string(*it)).filename();
#endif
            std::ofstream(project_name + "/config.cfg")
                << "PROJECT_NAME=" << proj_path_name << "\n"
                << "PROJECT_VERSION=1.0.0\n"
                << "PROJECT_BUILD_DIRECTORY=build/debug\n"
                << "PROJECT_OUTPUT_FILE=" << proj_path_name << "\n";
            logBuild("Created", project_name + "/config.cfg");
            std::ofstream(project_name + "/README.md")
                << "# " << proj_path_name;
            logBuild("Created", project_name + "/README.md");
            std::ofstream(project_name + "/src/main.elz")
                << "// " << proj_path_name << '\n'
                << "import \"ESL/IO\";\n"
                << "funct main {\n"
                << "\tPrintln(\"Hello, world!\");\n"
                << "}\n";
            logBuild("Created", project_name + "/src/main.elz");
            std::cout << "\nProject '" << proj_path_name << "' has been created successfully!\n";
            return (EXIT_SUCCESS);
        }
        else if (arg == "-ASM")
        {
            output_file_type = eliz::ElizLLVM::OutputFileType::ASM_FILE;
        }
        else if(arg == "-OBJ")
        {
            output_file_type = eliz::ElizLLVM::OutputFileType::OBJECT_CODE;
        }
        else if (arg == "-LLVM")
        {
            output_file_type = eliz::ElizLLVM::OutputFileType::LLVM_IR;
        }
        else if (arg == "-v" || arg == "--version")
        {
            std::cout << "Eliz v" << eliz::VERSION << "\n";
            std::cout << "Current platform: " << llvm::sys::getDefaultTargetTriple() << "\n";
            return 0;
        }
        else if (arg == "-o" || arg == "--output")
        {
            if(!NEXT_EXISTS())
            {
                eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "Missing arguments for '"+arg+"'").log();
                break;
            }
            output_file = *++it;

            if(FS::path(output_file).filename().empty())
            {
                eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "'"+output_file+"' is not a valid file path").log();
                return EXIT_FAILURE;
            }
            continue;
        }
        else if(arg == "-l" || arg == "--link")
        {
            if(!NEXT_EXISTS())
            {
                eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "Missing arguments for '"+arg+"'").log();
                break;
            }
            links.push_back(*++it);
            continue;
        }
        else {
            eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "Unknown command line argument '"+arg+"'").log();
            continue;
        }
    }

    DEBUG << std::endl;
    DEBUG << "[DEBUG] Input file: " << input_file << "\n";
    DEBUG << "[DEBUG] Output file: " << output_file << "\n";

    if(execution_type != NONE) {
        eliz::compile(input_file);

#if defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || defined(__NT__)
        eliz::ELLVM = new eliz::ElizLLVM(wstr_to_str(FS::path(input_file)));
#else
        eliz::ELLVM = new eliz::ElizLLVM(FS::path(input_file));
#endif

        DEBUG << "\nGenerated LLVM-IR:\n\n";
        eliz::ELLVM->produceOutput(eliz::ast, output_file, output_file_type, links);
        DEBUG << "That's it!\n";

        if(execution_type == RUN) {
            if(output_file_type != eliz::ElizLLVM::OutputFileType::EXECUTABLE_FILE)
            {
                eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "The generated output file is not an executable, therefore cannot be run").log();
                return 0;
            }
            logBuild("Running", eliz::ELLVM->outputFile);

            if(eliz::ELLVM->outputFile.empty())
            {
                eliz::Exception(eliz::UNHANDLED_EXCEPTION, 0, "Could not create the output").log();
                return EXIT_FAILURE;
            }

            const int errcode = system(("./"+eliz::ELLVM->outputFile).c_str()); 

            _PRINTCOLORED(("\nProcess finished with exit code: "+std::to_string(WEXITSTATUS(errcode))+"\n").c_str(), (
                WEXITSTATUS(errcode) != 0 ? _RED : _GREEN 
            ));
        }
    }

    return 0;
}

std::chrono::time_point<std::chrono::system_clock> chstart = std::chrono::system_clock::now();

int main(int argc, char *argv[])
{
    if (argc <= 1)
        eliz::repl();

    std::vector<std::string> argvec = argv_to_vec(argc, argv);
    int res = handle_argv(argvec);
    delete eliz::ast;


    std::chrono::time_point<std::chrono::system_clock> chend = std::chrono::system_clock::now();
    std::chrono::duration<double> elapsed_sec = chend - chstart;

    DEBUG << "Elapsed time: " << elapsed_sec.count() << "s\n";
    DEBUG << "Size of i32: " << eliz::getTySizeInBits(eliz::typeMap["i64"]) << "\n";

    return res;
}