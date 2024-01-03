#pragma once

namespace eliz
{
    llvm::Value *import_stmt::codegen(CodegenConfig cfg)
    {
        if (FS::path(path).extension().empty())
            path += ".elz";

        if (!FS::exists(path) && FS::is_directory("import"))
            path = "import/" + path;

        std::ifstream modFile(path);
        if (!modFile.good())
        {
            ELLVM->errLog("Unable to open file path '" + path + "'", position);
            return nullptr;
        }
        std::string mod((std::istreambuf_iterator<char>(modFile)),
                        (std::istreambuf_iterator<char>()));

        OPENED_FILES[FS::path(path)] = mod;
        FS::path old_path = FS::current_path();
        FS::current_path(FS::path(path).parent_path());
        DEBUG << "----- IMPORT (" << path << ") -----\n";
        DEBUG << mod << "\n";
        DEBUG << "-----------------------------------\n";

        eliz::Lexer lex{mod, path};
        token_list lexOut;
        lex.scan(lexOut);
        eliz::Parser parser{lexOut, path};
        program *progOut;
        debug("[IMPORT STMT] progOut = parser.produce_ast();");
        progOut = parser.produce_ast();
        debug("[IMPORT STMT_end] progOut = parser.produce_ast();");
        ELLVM->compile(progOut);
        FS::current_path(old_path);
        return nullptr;
    }
} // namespace eliz
