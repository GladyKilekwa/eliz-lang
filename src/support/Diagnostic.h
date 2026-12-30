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
        ~Diagnostics() { flush(); }

        void report(Diagnostic diagnostic);                 // counts it; printed by flush()
        void error(std::string message, std::optional<SourceLocation> at = std::nullopt);   // shortcut for report(...)
        void warning(std::string message, std::optional<SourceLocation> at = std::nullopt); // shortcut for report(...)
        void flush(); // prints everything reported so far to Stream::Err, sorted by position

        bool has_errors() const { return error_count_ > 0; }
        std::size_t error_count() const { return error_count_; }

    private:
        static void print(const Diagnostic &diagnostic);

        std::vector<Diagnostic> pending_;
        std::size_t error_count_ = 0;
        std::size_t warning_count_ = 0;
    };

} // namespace eliz