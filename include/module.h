#pragma once

#include <string>
#include <vector>
#include <stdint.h>
#include "ast.h"

namespace eliz
{
    class Module
    {
    private:
        std::string mName;
        FS::path mPath;
        program *mAST;

    public:
        Module(std::string Name, FS::path Path, program *AST = nullptr)
            : mName(Name), mPath(Path), mAST(AST) {}

        Module &setAST(program *AST)
        {
            mAST = AST;
            return *this;
        }

        program *getAST()
        {
            return mAST;
        }

        FS::path getPath()
        {
            return mPath;
        }

        std::string getName()
        {
            return mName;
        }

        int compile()
        {
            eliz::debug("------- COMPILE METHOD -------- File: " + mPath.string());
            std::string code;
            std::string file = mPath.string();

            std::optional<std::string> codeOpt = bsc::readF(file);
            if (!codeOpt.has_value())
            {
                eliz::Exception(UNHANDLED_EXCEPTION, 0, ("File '" + file + "' was not found or unreadable"), file, 0, 0).log();
                return (EXIT_FAILURE);
            }

            code = codeOpt.value();
            OPENED_FILES[FS::path(file)] = code;

            if (code.empty() || (code.size() <= 1 && code.front() == (char)0))
            {
                eliz::Exception(UNHANDLED_EXCEPTION, 1, ("File '" + file + "' is empty"), file, 0, 0).log();
                return (EXIT_SUCCESS);
            }

            eliz::debug("--------- LEXING... --------- File: " + file);
            Lexer lexer(code, file);
            lexer.scan(lex_out);

            eliz::debug("--------- PARSING... --------- File: " + file);
            Parser parser(lex_out, file);
            eliz::debug("--------- PRODUCING AST ------- File: " + file);
            mAST = parser.produce_ast();
            ast = mAST;
            eliz::debug("--------- AFTER PRODUCING AST ------- File: " + file);

#ifdef DEBUG_MODE
            eliz::debug("---------- LOGGING TOKENS ----------- File: " + file);
            DEBUG << "PROGRAM TOKENS: " << std::endl;
            for (token_list::iterator x{lex_out.begin()}; x != lex_out.end(); x++)
            {
                DEBUG << "TYPE: " << x->type_ << "\t\tCONTENT: " << x->value << "\t\t(" << TOKEN_TYPE_TO_STRING[x->type_] << ")";
                if (x->name != "NULL")
                    DEBUG << "\t\tNAME: " << x->name << "\n";

                else
                    DEBUG << "\n";
            }
            DEBUG << "\n\nLEXING TERMINATED. Total tokens found: " << lex_out.size() << std::endl;

            DEBUG << "\n\nPARSING TERMINATED. Total nodes found: " << ast->body.size() << std::endl;
            DEBUG << "COMPILATION TO AST TERMINATED." << std::endl;
#endif // DEBUG_MODE

            return 0;
        }
    };

    typedef enum PackageType
    {
        BIN_PKG,
        LIB_PKG
    } PackageType;

    typedef enum PackageBuildMode
    {
        DEBUG_BUILD_MODE,
        RELEASE_BUILD_MODE
    } PackageBuildMode;

    class Package
    {
    private:
        std::map<std::string, Module *> mModules;
        std::string mName;
        std::string mVersion = "1.0.0";
        PackageType mType = PackageType::BIN_PKG;
        PackageBuildMode mBuildMode = PackageBuildMode::DEBUG_BUILD_MODE;
        std::string mOutputFile;

    public:
        Package(std::string Name, std::map<std::string, Module *> Modules = {}, PackageType Type = PackageType::BIN_PKG, std::string Version = "1.0.0")
            : mName(Name), mModules(Modules) {}

        Package &addModule(Module *M)
        {
            mModules[M->getName()] = M;
            return *this;
        }

        Module *getModule(std::string MPath)
        {
            return mModules.at(MPath);
        }

        std::string getName()
        {
            return mName;
        }

        Package &setVersion(std::string Ver)
        {
            mVersion = Ver;
            return *this;
        }

        std::string getVersion()
        {
            return mVersion;
        }

        Package &setType(PackageType Type)
        {
            mType = Type;
            return *this;
        }

        PackageType getType()
        {
            return mType;
        }

        Package &setBuildMode(PackageBuildMode Mode)
        {
            mBuildMode = Mode;
            return *this;
        }

        PackageBuildMode getBuildMode()
        {
            return mBuildMode;
        }

        Package &setOutputFile(std::string File)
        {
            mOutputFile = File;
            return *this;
        }

        std::string getOutputFile()
        {
            return mOutputFile;
        }

        static Package *create(std::string PackageName, bool _Verbose = false)
        {
            try
            {
                FS::create_directory(PackageName);

                FS::create_directory(PackageName + "/build");
                if (_Verbose)
                    std::clog << "  Created: " << PackageName << "/build\n";

                FS::create_directory(PackageName + "/build/debug");
                if (_Verbose)
                    std::clog << "  Created: " << PackageName << "/build/debug\n";

                FS::create_directory(PackageName + "/build/release");
                if (_Verbose)
                    std::clog << "  Created: " << PackageName << "/build/release\n";

                std::ofstream(PackageName + "/eliz.json")
                    << "{\n"
                    << "\t\"name\": \"" << PackageName << "\",\n"
                    << "\t\"type\": \"bin\",\n"
                    << "\t\"version\": \"1.0.0\",\n"
                    << "\t\"buildMode\": \"debug\",\n"
                    << "\t\"outputFile\": \"" << PackageName << "\"\n"
                    << "}\n";

                if (_Verbose)
                    std::clog << "  Created: " << PackageName << "/eliz.json\n";

                std::ofstream(PackageName + "/README.md")
                    << "# " << PackageName << "\n";

                if (_Verbose)
                    std::clog << "  Created: " << PackageName << "/README.md\n";

                FS::create_directory(PackageName + "/src");
                if (_Verbose)
                    std::clog << "  Created: " << PackageName << "/src\n";

                std::ofstream(PackageName + "/src/main.elz")
                    << "// " << PackageName << '\n'
                    << "module Main;\n"
                    << "import \"ESL/IO\";\n\n"
                    << "funct @i32 main(argc @i32, argv @**i8) {\n"
                    << "    Println(\"Hello, world!\");\n"
                    << "}\n";

                if (_Verbose)
                    std::clog << "  Created: " << PackageName << "/src/main.elz\n";
            }
            catch (FS::filesystem_error &e)
            {
                std::cerr << "Error when creating the project directory: " << e.what() << "\n";
                return nullptr;
            }

            Module *mainMod = new Module("Main", FS::path("src/main.elz"), nullptr);
            Package *pkg = new Package(PackageName, std::map<std::string, Module *>{
                                                        {"Main", mainMod}});

            return pkg;
        }
    };
} // namespace eliz
