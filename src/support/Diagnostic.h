#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace eliz {
    struct SourceLocation {
        std::string_view file;
        std::uint32_t line = 0;   // 1-based
        std::uint32_t column = 0; // 1-based
    };

    enum class Severity : unsigned char { Error, Warning, Note };

    struct Diagnostic {
        Severity severity;
        std::optional<SourceLocation> location;
        std::string message;
        std::vector<Diagnostic> notes;
    };

    class Diagnostics {
    public:
        void report(Diagnostic diagnostic);                 // prints to Stream::Err and counts it
        void error(std::string message, std::optional<SourceLocation> at = std::nullopt);   // shortcut for report(...)
        void warning(std::string message, std::optional<SourceLocation> at = std::nullopt); // shortcut for report(...)

        bool has_errors() const { return error_count_ > 0; }
        std::size_t error_count() const { return error_count_; }

    private:
        std::size_t error_count_ = 0;
        std::size_t warning_count_ = 0;
    };

} // namespace eliz