#include "support/Diagnostic.h"
#include "support/Console.h"

#include <format>
#include <print>
namespace eliz {

    void Diagnostics::report(Diagnostic diagnostic) {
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
                error_count_++;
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

                warning_count_++;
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