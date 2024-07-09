#pragma once

namespace eliz
{
    llvm::Value *ast::ImportStmt::codegen(CodegenContext cfg)
    {
        if (fs::path(path).extension().empty())
            path += ".elz";

        if (!fs::exists(path) && fs::is_directory("import"))
            path = "import/" + path;

        std::ifstream modFile(path);
        if (!modFile.good())
        {
            ELLVM->errLog("Unable to open file path '" + path + "'", position);
            return nullptr;
        }
        std::string mod((std::istreambuf_iterator<char>(modFile)),
                        (std::istreambuf_iterator<char>()));

        Module *modul = new Module(fs::path(path).stem().string(), fs::path(path));
        modul->compile();

        OPENED_FILES[fs::path(path)] = mod;
        fs::path old_path = fs::current_path();
        fs::current_path(fs::path(path).parent_path());

        DEBUG << "----- IMPORT (" << path << ") -----\n";
        DEBUG << mod << "\n";
        DEBUG << "-----------------------------------\n";

        ELLVM->compile(modul->getAST());
        fs::current_path(old_path);

        return nullptr;
    }
} // namespace eliz
