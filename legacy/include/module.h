#pragma once

#include <string>
#include <vector>
#include <stdint.h>
#include "AST.h"

namespace eliz
{
    enum class ProjectType
    {
        MODULE_PROJ,
        PKG_PROJ,
        LIB_PROJ
    };

    std::string projTypeToStr(ProjectType t)
    {
        return (
            t == ProjectType::MODULE_PROJ ? "module"
                                          : "package");
    }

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

        Module &setName(std::string Name)
        {
            mName = Name;
            return *this;
        }

        int compile()
        {
            DEBUG << "------- COMPILE METHOD -------- File: " << mPath.string();
            std::string code;
            std::string file = mPath.string();

            std::optional<std::string> codeOpt = bsc::readF(file);
            if (!codeOpt.has_value())
            {
                eliz::Exception(UNHANDLED_EXCEPTION, 0, ("File '" + file + "' was not found or unreadable"), file, 0, 0).log();
                exit(EXIT_FAILURE);
            }

            code = codeOpt.value();
            OPENED_FILES[FS::path(file)] = code;

            if (code.empty())
            {
                eliz::Exception(UNHANDLED_EXCEPTION, 1, ("File '" + file + "' is empty"), file, 0, 0).log();
                mAST = new program(node_pos(1, 0, this->getPath().string()));
                ast = mAST;
                return EXIT_SUCCESS;
            }

            eliz::debug("--------- LEXING... --------- File: " + file);
            Lexer lexer(code, file);
            lexer.scan(lex_out);

            eliz::debug("--------- PARSING... --------- File: " + file);
            Parser parser(lex_out, file);
            parser.set_parent_module(this);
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

            return EXIT_SUCCESS;
        }

        static Module *create(std::string ModName, FS::path ModPath = FS::path())
        {
            if (ModPath.empty())
                ModPath = ModName + ".elz";

            std::ofstream(ModPath)
                << "// " << ModName << "\n"
                << "module " << ModName << ";\n"
                << "import \"ESL/IO\";\n\n"
                << "funct @i32 main(argc @i32, argv @**i8) {\n"
                << "    Println(\"Hello, world!\");\n"
                << "    return;\n"
                << "}\n";

            return new Module(ModName, ModPath);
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
        FS::path mPath;
        std::string mName;
        std::string mVersion = "1.0.0";
        PackageType mType = PackageType::BIN_PKG;
        PackageBuildMode mBuildMode = PackageBuildMode::DEBUG_BUILD_MODE;
        std::string mOutputFile;

    public:
        Package(std::string Name, FS::path Path = "", std::map<std::string, Module *> Modules = {}, PackageType Type = PackageType::BIN_PKG, std::string Version = "1.0.0", std::string OutputFile = "")
            : mName(Name), mModules(Modules), mType(Type), mVersion(Version), mPath(Path), mOutputFile(OutputFile)
        {
            if (mPath.empty())
                mPath = mName;

            if (mOutputFile.empty())
                mOutputFile = mName;
        }

        Package &addModule(Module *M)
        {
            mModules[M->getName()] = M;
            return *this;
        }

        Module *createModule(std::string ModuleName, std::string SubDir = "src")
        {
            FS::path modulePath = mPath.string() + "/" + SubDir + "/" + ModuleName + ".elz";

            std::ofstream(modulePath)
                << "// " << ModuleName << '\n'
                << "module " << ModuleName << ";\n\n"
                << "funct<T> @T add(a @T, b @T) {\n"
                << "    return a + b;\n"
                << "}\n";

            Module *mod = new Module(ModuleName, modulePath);
            addModule(mod);
            return mod;
        }

        int deleteModule(std::string ModuleName)
        {
            Module *mod = nullptr;
            mod = getModule(ModuleName);

            if (!mod)
                return -1;

            FS::remove(mod->getPath());
            mModules.erase(ModuleName);
            return 0;
        }

        Module *getModule(std::string MName)
        {
            try
            {
                return mModules.at(MName);
            }
            catch (std::out_of_range &e)
            {
                return nullptr;
            }
        }

        const std::map<std::string, Module *> getModulesList() const
        {
            return mModules;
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

        FS::path getPath()
        {
            return mPath;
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

                std::ofstream(PackageName + "/eliz_pkg.json")
                    << "{\n"
                    << "\t\"name\"      : \"" << PackageName << "\",\n"
                    << "\t\"type\"      : \"bin\",\n"
                    << "\t\"version\"   : \"1.0.0\",\n"
                    << "\t\"buildMode\" : \"debug\",\n"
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
                std::cerr << "Error when creating the package directory: " << e.what() << "\n";
                return nullptr;
            }

            Module *mainMod = new Module("Main", FS::path("src/main.elz"), nullptr);
            Package *pkg = new Package(PackageName, PackageName, std::map<std::string, Module *>{{"Main", mainMod}});

            return pkg;
        }

        static Package *open(FS::path dir)
        {
            if (!FS::exists(dir))
            {
                return nullptr;
            }

            if (!FS::is_regular_file(dir.string() + "/eliz.json"))
            {
                Exception(ExceptionType::UNHANDLED_EXCEPTION, false, "'eliz.json' not found in the package '" + dir.string() + "'").log();
                return nullptr;
            }

            DEBUG << "-- [Package::open 1] --\n";
            bsc::JSON::JSONFile cfg = bsc::JSON::parseFile(dir.string() + "/eliz.json");
            if (!cfg.hasKey("name"))
            {
                Exception(ExceptionType::UNHANDLED_EXCEPTION, false, "No 'name' field found in the package 'eliz.json'", dir.string() + "/eliz.json").log();
                return nullptr;
            }

            DEBUG << "-- [Package::open 2] --\n";

            if (!cfg.hasKey("version"))
            {
                Exception(ExceptionType::UNHANDLED_EXCEPTION, false, "No 'version' field found in the package 'eliz.json'", dir.string() + "/eliz.json").log();
                return nullptr;
            }

            if (cfg.getValueFromKey("name")->getType() != bsc::JSON::JSONValueType::JSON_STRING)
            {
                Exception(ExceptionType::UNHANDLED_EXCEPTION, false, "The 'name' field is not of the expected type 'String'", dir.string() + "/eliz.json").log();
                return nullptr;
            }

            if (cfg.getValueFromKey("version")->getType() != bsc::JSON::JSONValueType::JSON_STRING)
            {
                Exception(ExceptionType::UNHANDLED_EXCEPTION, false, "The 'version' field is not of the expected type 'String'", dir.string() + "/eliz.json").log();
                return nullptr;
            }

            Package *pkg = new Package(bsc::getDerivedFromBase<bsc::JSON::JSONValue, bsc::JSON::String>(cfg.getValueFromKey("name"))->getData(), dir, {}, eliz::BIN_PKG, bsc::getDerivedFromBase<bsc::JSON::JSONValue, bsc::JSON::String>(cfg.getValueFromKey("version"))->getData());

            DEBUG << "Modules in " << pkg->getPath() << ":\n";
            for (const auto &subf : FS::recursive_directory_iterator(pkg->getPath().string() + "/src"))
            {
                if (FS::is_regular_file(subf))
                {
                    DEBUG << "* " << subf << "\n";
                    pkg->addModule(
                        new Module(subf.path().stem().string(), subf.path()));
                }
            }

            return pkg;
        }
    };

    void Parser::set_parent_module(eliz::Module *mod)
    {
        this->parent_module = mod;
    }

    stmt *Parser::parse_module_decl()
    {
        auto kw = eat(KEYWORD);
        auto module_name = parse_identifier_expr();

        this->parent_module->setName(module_name->symbol);
        auto pos = node_pos(kw.pos.line, kw.pos.start, module_name->position.end, kw.pos.file);

        return new module_decl(module_name, pos);
    }
} // namespace eliz
