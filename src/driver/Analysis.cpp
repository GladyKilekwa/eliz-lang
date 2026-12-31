#include "driver/Analysis.h"

namespace eliz {
    Analysis::Analysis(const Options &options, Diagnostics &diags) : options_(options), loader_(options, diags), checker_(diags) {}

    bool Analysis::run(std::map<std::filesystem::path, std::string> unsaved) {
        loader_.set_unsaved(std::move(unsaved));
        for (const auto &input : options_.inputs)
            if (!loader_.load(input)) return false;
        if (options_.prelude && !loader_.load_prelude()) return false;
        runtime_ = loader_.load_runtime();
        if (!runtime_) return false;

        // Only files that parsed cleanly are checked: half-parsed code gives bogus errors. An
        // import of one that didn't is left out, like one that couldn't be found.
        for (const LoadedFile &file : loader_.files()) {
            if (!file.parsed_cleanly) continue;
            sema::SourceUnit unit{.ast = &file.ast, .is_prelude = file.is_prelude};
            for (const LoadedFile *imported : file.imports) {
                const bool usable = imported && imported->parsed_cleanly;
                unit.imports.push_back(usable ? &imported->ast : nullptr);
            }
            units_.push_back(std::move(unit));
        }
        checker_.check(units_);
        return true;
    }
} // namespace eliz
