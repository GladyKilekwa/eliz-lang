#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include "Eliz.h"
#include "Lexer.h"
#include "AST.h"
#include "Parser.h"
#include "IR/Generator.h"
#include "llvm/Codegen.h"

namespace eliz {
    enum class CompilationOutputType {
        Executable,
        ObjectFile,
        AssemblyFile,
        LLVMIR
    };

    class Package;

    class Module {
    private:
        std::string _name;
        fs::path _path;
        ast::Program* _ast = nullptr;
        std::map<std::string, Module*> _imported_modules;
        Package* _parent_pkg = nullptr;


    public:
        Module(
            std::string name,
            fs::path path,
            ast::Program *AST = nullptr,
            Package* parent_package = nullptr
        )
            : _name(name),
              _path(path),
              _ast(AST),
              _parent_pkg(parent_package)
        {}

        Module& setAST(ast::Program* AST) {
            _ast = AST;
            return *this;
        }

        inline const ast::Program* getAST() const {
            return _ast;
        }

        inline fs::path getPath() {
            return _path;
        }

        inline std::string getName() {
            return _name;
        }

        Module& setName(std::string name) {
            _name = name;
            return *this;
        }

        inline Package* getParentPackage() {
            return _parent_pkg;
        }

        Module& setParentPackage(Package* pkg) {
            _parent_pkg = pkg;
            return *this;
        }

        int compile(fs::path outputFile, CompilationOutputType outputFileType) {
            DEBUG << "[Module.h] Module compile (path: " << _path.string() << ")\n\n";
            std::string code;
            std::string file = _path.generic_string();

            std::optional<std::string> codeOpt = bsc::readF(file);

            if (!codeOpt.has_value()) {
                Exception(
                    ExceptionType::UnhandledException,
                    ExceptionKind::Error,
                    "File `" + file + "` was not found or unreadable"
                ).log();
                    
                return -1;
            }

            code = codeOpt.value();
            open_files_content[_path] = code;

            if (code.empty()) {
                Exception(
                    ExceptionType::UnhandledException, 
                    ExceptionKind::Warning,
                    "File `" + file + "` is empty"
                ).log();
                return EXIT_SUCCESS;
            }

            eliz::debug("[Module.h] Lexing " + file + "...");
            Lexer lexer;
            auto raw_tk_stream = lexer.scan(
                code, _path
            );
            eliz::debug("[Module.h] Checking lexing errors...");

            if (!raw_tk_stream.has_value()) {
                Exception(
                    ExceptionType::CompilationException,
                    ExceptionKind::Error,
                    "Failed to tokenize the file `" + _path.generic_string() + "`"
                ).log();

                return -1;
            }

            eliz::debug("[Module.h] No lexing errors! Extracting token stream...");

            auto tk_stream = raw_tk_stream.value();

            eliz::debug("[Module.h] Lexing completed! Total tokens found: " + std::to_string(tk_stream.size()));
            eliz::debug("[Module.h] Parsing " + file + "...");

            Parser parser (&tk_stream, file);

            eliz::debug("[Module.h] Generating the AST...");
            
            _ast = parser.produce_ast();

            eliz::debug("[Module.h] AST of `" + file + "` successfully generated!");

#ifdef DEBUG_MODE
            DEBUG << "PROGRAM TOKENS: " << std::endl;
            for (TokenStream::iterator x{tk_stream.begin()}; x != tk_stream.end(); x++)
            {
                DEBUG << "TYPE: " << x->type_ << "\t\tCONTENT: " << x->value << "\t\t(" << (int) x->type_ << ")";
                if (x->name != "NULL")
                    DEBUG << "\t\tNAME: " << x->name << "\n";
                else
                    DEBUG << "\n";
            }
#endif // DEBUG_MODE

            DEBUG << "[Module.h] AST of `" << file << "`:\n";
            DEBUG << bsc::JSON::format(_ast->toJSON().toString()) << "\n";
            std::ofstream("tree.json") << bsc::JSON::format(_ast->toJSON().toString()) << "\n";

            ir::IRGenerator irgen;
            std::ostringstream irout;

            DEBUG << "[1] Here in IR generation\n";
            ir::IRModule* irmodule = irgen.compileToIR(_ast, _name);
            DEBUG << "[2] Here in IR generation\n";
            irmodule->print(irout);
            DEBUG << "[3] Here in IR generation\n";
            std::cout << irout.str() << std::endl;
            DEBUG << "[4] Here in IR generation\n";

            std::ofstream("eliz_ir.ll") << irout.str() << "\n";

            codegen::LLVMGenerator llvmgen (_name);
            llvmgen.compile(irmodule);
            llvmgen.write();


            return 0;
        }

        inline const std::string toString() {
            return _name + " (module) @ " + fs::canonical(_path).generic_string();
        }

        static Module* create(std::string ModName, fs::path ModPath = fs::path()) {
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

        static Module* open(fs::path module_path) {
            Module* mod = new Module(
                module_path.stem().generic_string(),
                module_path
            );

            return mod;
        }
    };

    typedef enum PackageType
    {
        BIN_PKG,
        LIB_PKG
    } PackageType;

    enum class PackageBuildMode
    {
        DEBUG_BUILD_MODE,
        RELEASE_BUILD_MODE
    };

    class Package {
    private:
        std::map<std::string, Module *> _modules;
        fs::path _path;
        std::string _name;
        std::string _version = "1.0.0";
        PackageType _type = PackageType::BIN_PKG;
        PackageBuildMode _build_mode = PackageBuildMode::DEBUG_BUILD_MODE;
        fs::path _output_file;

    public:
        Package(std::string Name, fs::path Path = "", std::map<std::string, Module *> Modules = {}, PackageType Type = PackageType::BIN_PKG, std::string Version = "1.0.0", fs::path OutputFile = "")
            : _name(Name), _modules(Modules), _type(Type), _version(Version), _path(Path), _output_file(OutputFile)
        {
            if (_path.empty())
                _path = _name;

            if (_output_file.empty())
                _output_file = _name;
        }

        int compile(CompilationOutputType output_file_type = CompilationOutputType::Executable) {
            if(getType() == PackageType::LIB_PKG) {
                TODO;
                return 0;
            }

            Module *main_mod = getModule("main");

            if (!main_mod) {
                Exception(
                    ExceptionType::CompilationException,
                    ExceptionKind::Error,
                    "Could not find the `main` module of the package `" + _name + "`"
                ).log();

                return -1;
            }

            fs::path output_path = fs::canonical(_path)/"build"/(_build_mode == PackageBuildMode::DEBUG_BUILD_MODE ? "debug" : "release");

            if (!fs::is_directory(output_path)) {
                fs::create_directories(output_path);
            }

            output_path = output_path/_output_file;

            int status = main_mod->compile(
                output_path,
                output_file_type
            );

            return status;
        }

        Package& addModule(Module *M) {
            _modules[M->getName()] = M;
            return *this;
        }

        Module* createModule(std::string ModuleName, std::string SubDir = "src", std::string Content = "") {
            fs::path modulePath = _path.generic_string() + "/" + SubDir + "/" + ModuleName + ".elz";

            if (Content.empty())
                std::ofstream(modulePath)
                    << "// " << ModuleName << '\n'
                    << "module " << ModuleName << ";\n\n"
                    << "funct<T> @T add(a @T, b @T) {\n"
                    << "    return a + b;\n"
                    << "}\n";
            else {
                std::ofstream(modulePath) << Content << "\n";
            }

            Module* mod = new Module(ModuleName, modulePath);
            addModule(mod);
            mod->setParentPackage(this);

            return mod;
        }

        int deleteModule(std::string ModuleName) {
            Module* mod = getModule(ModuleName);

            if (!mod)
                return -1;

            _modules.erase(ModuleName);
            fs::remove(mod->getPath());
            return 0;
        }

        Module* getModule(std::string MName) {
            auto m = _modules.find(MName);
            return m == _modules.end() ? nullptr : m->second;
        }

        inline const std::map<std::string, Module *> getModulesList() {
            return _modules;
        }

        inline std::string getName() {
            return _name;
        }

        Package& setVersion(std::string Ver) {
            _version = Ver;
            return *this;
        }

        inline const std::string getVersion() {
            return _version;
        }

        Package& setType(PackageType Type) {
            _type = Type;
            return *this;
        }

        inline PackageType getType() {
            return _type;
        }

        Package& setBuildMode(PackageBuildMode Mode) {
            _build_mode = Mode;
            return *this;
        }

        inline PackageBuildMode getBuildMode() {
            return _build_mode;
        }

        Package& setOutputFile(std::string File) {
            _output_file = File;
            return *this;
        }

        inline std::string getOutputFile() {
            return _output_file.string();
        }

        inline fs::path getPath() {
            return _path;
        }

        inline const std::string toString() {
            return _name + " v" + _version + " (package) @ " + fs::canonical(_path).generic_string();
        }

        static Package* create(std::string PackageName, bool _Verbose = false)
        {
            try
            {
                fs::create_directory(PackageName);

                fs::create_directory(PackageName + "/build");
                if (_Verbose)
                    std::clog << "  Created: " << PackageName << "/build\n";

                fs::create_directory(PackageName + "/build/debug");
                if (_Verbose)
                    std::clog << "  Created: " << PackageName << "/build/debug\n";

                fs::create_directory(PackageName + "/build/release");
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
                    std::clog << "  Created: " << PackageName << "/eliz_pkg.json\n";

                std::ofstream(PackageName + "/README.md")
                    << "# " << PackageName << "\n"
                    << "## This is a sample text generated by the Eliz compiler.\n"
                    << "## Everything here can be deleted.\n\n"
                    << __LOREM_IPSUM
                    << "\n";

                if (_Verbose)
                    std::clog << "  Created: " << PackageName << "/README.md\n";

                fs::create_directory(PackageName + "/src");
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
            catch (fs::filesystem_error &e)
            {
                std::cerr << "Error when creating the package directory: " << e.what() << "\n";
                return nullptr;
            }

            Module* mainMod = new Module("main", fs::path("src/main.elz"));
            Package* pkg = new Package(PackageName, PackageName);

            pkg->addModule(mainMod);
            mainMod->setParentPackage(pkg);

            return pkg;
        }

        static Package* open(fs::path dir)
        {
            if (!fs::exists(dir)) {
                return nullptr;
            }

            if (!fs::is_regular_file(dir/"eliz_pkg.json")) {
                Exception(
                    ExceptionType::UnhandledException,
                    ExceptionKind::Error,
                    "`eliz_pkg.json` not found in the directory '" + dir.generic_string() + "'"
                ).log();
                return nullptr;
            }

            DEBUG << "-- [Package::open 1] --\n";
            bsc::JSON::JSONFile cfg = bsc::JSON::parseFile(dir.string() + "/eliz_pkg.json");
            if (!cfg.hasKey("name"))
            {
                Exception(ExceptionType::UnhandledException, ExceptionKind::Error, "No 'name' field found in the package 'eliz_pkg.json'").log();
                return nullptr;
            }

            DEBUG << "-- [Package::open 2] --\n";

            if (!cfg.hasKey("version"))
            {
                Exception(ExceptionType::UnhandledException, ExceptionKind::Error, "No 'version' field found in the package 'eliz_pkg.json'").log();
                return nullptr;
            }

            if (cfg.getValueFromKey("name")->getType() != bsc::JSON::JSONValueType::JSON_STRING)
            {
                Exception(ExceptionType::UnhandledException, ExceptionKind::Error, "The 'name' field is not of the expected type `String`").log();
                return nullptr;
            }

            if (cfg.getValueFromKey("version")->getType() != bsc::JSON::JSONValueType::JSON_STRING)
            {
                Exception(
                    ExceptionType::UnhandledException,
                    ExceptionKind::Error,
                    "The 'version' field is not of the expected type `String`"
                ).log();
                return nullptr;
            }

            if (!cfg.hasKey("type")) {
                Exception(
                    ExceptionType::UnhandledException,
                    ExceptionKind::Error,
                    "No `type` field found in the package 'eliz_pkg.json'"
                ).log();
                return nullptr;
            }

            if (!cfg.hasKey("buildMode")) {
                Exception(
                    ExceptionType::UnhandledException,
                    ExceptionKind::Error,
                    "No `buildMode` field found in the package 'eliz_pkg.json'"
                ).log();
                return nullptr;
            }

            if (!cfg.hasKey("outputFile")) {
                Exception(
                    ExceptionType::UnhandledException,
                    ExceptionKind::Error,
                    "No `outputFile` field found in the package 'eliz_pkg.json'"
                ).log();
                return nullptr;
            }

            Package *pkg = new Package(
                bsc::getDerivedFromBase<bsc::JSON::JSONValue, bsc::JSON::String>(cfg.getValueFromKey("name"))->getData(),
                dir,
                {},
                eliz::BIN_PKG,
                bsc::getDerivedFromBase<bsc::JSON::JSONValue, bsc::JSON::String>(cfg.getValueFromKey("version"))->getData(),
                bsc::getDerivedFromBase<bsc::JSON::JSONValue, bsc::JSON::String>(cfg.getValueFromKey("outputFile"))->getData()
            );

            DEBUG << "Modules in " << pkg->getPath() << ":\n";
            for (const auto &subf : fs::recursive_directory_iterator(pkg->getPath().string() + "/src"))
            {
                if (fs::is_regular_file(subf))
                {
                    DEBUG << "* " << subf << "\n";
                    pkg->addModule(
                        new Module(subf.path().stem().string(), subf.path(), nullptr, pkg)
                    );
                }
            }

            return pkg;
        }
    };

    // namespace ast
    // {
    //     void Parser::set_parent_module(eliz::Module *mod)
    //     {
    //         this->parent_module = mod;
    //     }

    //     Stmt *Parser::parse_module_decl()
    //     {
    //         auto kw = eat(KEYWORD);
    //         auto module_name = parse_identifier_expr();

    //         this->parent_module->setName(module_name->symbol);
    //         auto pos = NodePos(kw.pos.line, kw.pos.start, module_name->position.end, kw.pos.file);

    //         return new ModuleDeclStmt(module_name, pos);
    //     }
    // } // namespace AST
} // namespace eliz
