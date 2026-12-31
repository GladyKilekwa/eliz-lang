#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace eliz::lsp {
    // A pub name another file could use after importing the module it's in
    struct Importable {
        enum class Kind { Function, Struct, Enum, Interface, Alias, Constant };

        std::string name;        // join
        Kind kind;
        std::string signature;   // join(pieces @[]str, between @str) @str
        std::string doc;         // the // lines just above it
    };

    struct Module {
        std::filesystem::path file;
        std::string name;        // from its module line: string
        std::string import_path; // as an import writes it: "esl/string", or "./shapes" from the file asking
        std::vector<Importable> names;
    };

    // The modules a file could import: those in the library folders, and the .elz files next to
    // it and in the folders next to it. Each file is read again only once it changes on disk.
    class ModuleIndex {
    public:
        std::vector<const Module *> modules_for(const std::filesystem::path &file,
                                                const std::vector<std::filesystem::path> &library_folders);

        // the pub names every file sees without an import
        std::vector<std::string> prelude_names(const std::vector<std::filesystem::path> &library_folders);

    private:
        const Module *read(const std::filesystem::path &file, std::string import_path);

        struct Cached {
            std::filesystem::file_time_type changed;
            bool read = false;
            std::optional<Module> module; // nullopt when it has no module line, so can't be imported
        };
        std::map<std::filesystem::path, Cached> cache_;
    };
} // namespace eliz::lsp
