#pragma once

#include "driver/Loader.h"
#include "driver/Options.h"
#include "sema/Checker.h"
#include "support/Diagnostic.h"
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace eliz {
    // A program loaded and checked, without making any code: what eliz build does before
    // codegen, and all an editor needs. What it found stays valid while it exists.
    class Analysis {
    public:
        Analysis(const Options &options, Diagnostics &diags);

        // Loads options.inputs with their imports, the prelude and the runtime, then checks them.
        // False when an input couldn't be read or a library file is missing; diags says why.
        bool run(std::map<std::filesystem::path, std::string> unsaved = {});

        const Loader &loader() const { return loader_; }
        const sema::Checker &checker() const { return checker_; }
        std::span<const sema::SourceUnit> units() const { return units_; }
        const LoadedFile *runtime() const { return runtime_; }

    private:
        const Options &options_;
        Loader loader_;
        sema::Checker checker_;
        std::vector<sema::SourceUnit> units_;
        const LoadedFile *runtime_ = nullptr;
    };
} // namespace eliz
