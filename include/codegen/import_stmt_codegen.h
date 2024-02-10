#pragma once

namespace eliz
{
    llvm::Value *import_stmt::codegen(CodegenContext cfg)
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

        Module *modul = new Module(FS::path(path).stem().string(), FS::path(path));
        modul->compile();

        OPENED_FILES[FS::path(path)] = mod;
        FS::path old_path = FS::current_path();
        FS::current_path(FS::path(path).parent_path());

        DEBUG << "----- IMPORT (" << path << ") -----\n";
        DEBUG << mod << "\n";
        DEBUG << "-----------------------------------\n";

        ELLVM->compile(modul->getAST());
        FS::current_path(old_path);

        return nullptr;
    }
} // namespace eliz
