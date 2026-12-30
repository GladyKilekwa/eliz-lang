#include "support/Diagnostic.h"
#include "support/Console.h"

#include <algorithm>
#include <format>
#include <print>
#include <tuple>
namespace eliz {

    void Diagnostics::report(Diagnostic diagnostic) {
        if (diagnostic.severity == Severity::Error) error_count_++;
        if (diagnostic.severity == Severity::Warning) warning_count_++;
        pending_.push_back(std::move(diagnostic));
    }

    // The messages arrive out of order; sorting puts them back in the order of the source.
    void Diagnostics::flush() {
        std::stable_sort(pending_.begin(), pending_.end(), [](const Diagnostic &a, const Diagnostic &b) {
            if (!a.location || !b.location) return !a.location && b.location; // ones without a place come first
            return std::tie(a.location->file, a.location->line, a.location->column) <
                   std::tie(b.location->file, b.location->line, b.location->column);
        });
        for (const auto &diagnostic : pending_) print(diagnostic);
        pending_.clear();
    }

    void Diagnostics::print(const Diagnostic &diagnostic) {
        switch (diagnostic.severity) {
            case Severity::Error:
                if (diagnostic.location)
                    console::print(Stream::Err,
                                   std::format("\n[{}:{}:{}: err] Eliz: {} \n", diagnostic.location->file,
                                               diagnostic.location->line, diagnostic.location->column,
                                               diagnostic.message),
                                   Colour::Red);
                else {
                    console::print(Stream::Err, std::format("\n[err] Eliz: {} \n", diagnostic.message), Colour::Red);
                }
                break;
            case Severity::Warning:
                if (diagnostic.location)
                    console::print(Stream::Err,
                                   std::format("\n[{}:{}:{}: warn] Eliz: {} \n", diagnostic.location->file,
                                               diagnostic.location->line, diagnostic.location->column,
                                               diagnostic.message),
                                   Colour::Yellow);
                else {
                    console::print(Stream::Err, std::format("\n[warn] Eliz: {} \n", diagnostic.message), Colour::Yellow);
                }
                break;
            default:
                break;
        }
    }
    void Diagnostics::error(std::string message, std::optional<SourceLocation> at) {
        Diagnostics::report(Diagnostic{.severity = Severity::Error, .location = at, .message = std::move(message), .notes = {}});
    }

    void Diagnostics::warning(std::string message, std::optional<SourceLocation> at) {
        Diagnostics::report(Diagnostic{.severity = Severity::Warning, .location = at, .message = std::move(message), .notes = {}});
    }
} // namespace eliz