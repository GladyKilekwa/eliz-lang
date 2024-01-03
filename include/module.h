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

        void setAST(program *AST)
        {
            mAST = AST;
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
    };

    class Package
    {
    private:
        std::map<FS::path, Module *> mModules;
        std::string mName;

    public:
        Package(std::string Name, std::map<FS::path, Module *> Modules = {})
            : mName(Name), mModules(Modules) {}

        void addModule(Module *M)
        {
            mModules[M->getPath()] = M;
        }

        Module *getModule(FS::path MPath)
        {
            return mModules.at(MPath);
        }

        std::string getName()
        {
            return mName;
        }

        static Package *create(std::string PackageName, bool _Verbose = false)
        {
            FS::create_directory(PackageName);

            FS::create_directory(PackageName + "/src");
            if (_Verbose)
                std::clog << "  Created: " << PackageName << "/src\n";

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
                << "{"
                << "\t\"name\": \"" << PackageName << "\",\n"
                << "\t\"type\": \"bin\"\n"
                << "\t\"version\": \"1.0.0\",\n"
                << "\t\"buildMode\": \"debug\",\n"
                << "\t\"outputName\": \"" << PackageName << "\",\n"
                << "}\n";

            if (_Verbose)
                std::clog << "  Created: " << PackageName << "/eliz.json\n";

            std::ofstream(PackageName + "/README.md")
                << "# " << PackageName << "\n";

            if (_Verbose)
                std::clog << "  Created: " << PackageName << "/README.md\n";

            std::ofstream(PackageName + "/src/main.elz")
                << "// " << PackageName << '\n'
                << "module Main\n"
                << "import \"ESL/IO\";\n\n"
                << "funct @i32 main(argc @i32, argv @**i8) {\n"
                << "    Println(\"Hello, world!\");\n"
                << "}\n";

            if (_Verbose)
                std::clog << "  Created: " << PackageName << "/src/main.elz\n";

            Module *mainMod = new Module("Main", FS::path("src/main.elz"), nullptr);
            Package *pkg = new Package(PackageName, std::map<FS::path, Module*> {
                { FS::path("src/main.elz"), mainMod }
            });

            return pkg;
        }
    };
} // namespace eliz
