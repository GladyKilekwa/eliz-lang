#pragma once

#include <cassert>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace eliz {
    struct SourceLocation {
        std::string_view file;
        std::uint32_t line = 0;   // 1-based
        std::uint32_t column = 0; // 1-based
        std::uint32_t length = 0; // in bytes; 0 means a single point
    };

    enum class Severity : unsigned char { Error, Warning, Note };

    // A place in the source to underline, with an optional short message next to it.
    struct Label {
        SourceLocation location;
        std::string message;
        bool primary = false; // the problem itself (━); the others are related places (─)
    };

    // Replace the bytes at location with replacement. A length of 0 inserts.
    struct Edit {
        SourceLocation location;
        std::string replacement;
    };

    struct Suggestion {
        bool certain = false; // printed as "fix:" and applied by eliz fix; otherwise "try:", only shown
        std::string message;
        std::vector<Edit> edits; // empty means advice only, which is never certain
    };

    struct Diagnostic {
        Severity severity;
        std::string_view code; // a name like "unknown-field"; always a string literal, so a view is safe
        std::string message;   // the headline
        std::vector<Label> labels;
        std::string why; // at most one sentence; empty means none
        std::vector<Suggestion> suggestions;

        const SourceLocation *primary_location() const; // null when it isn't tied to a place

        static Diagnostic error(std::string_view code, std::string message) {
            return {.severity = Severity::Error, .code = code, .message = std::move(message)};
        }
        static Diagnostic warning(std::string_view code, std::string message) {
            return {.severity = Severity::Warning, .code = code, .message = std::move(message)};
        }

        // Each of these returns the diagnostic itself, so calls can be chained. `this Self &&self`
        // makes a chain on a temporary move along instead of copying (see the chat for details).
        template <typename Self> Self &&primary(this Self &&self, SourceLocation at, std::string message = {}) {
            self.labels.push_back(Label{.location = at, .message = std::move(message), .primary = true});
            return std::forward<Self>(self);
        }
        template <typename Self> Self &&related(this Self &&self, SourceLocation at, std::string message = {}) {
            self.labels.push_back(Label{.location = at, .message = std::move(message), .primary = false});
            return std::forward<Self>(self);
        }
        template <typename Self> Self &&because(this Self &&self, std::string why) {
            self.why = std::move(why);
            return std::forward<Self>(self);
        }
        template <typename Self> Self &&fix(this Self &&self, std::string message, std::vector<Edit> edits) {
            assert(!edits.empty() && "a fix must say what to change; use suggest() for advice");
            self.suggestions.push_back(Suggestion{.certain = true, .message = std::move(message), .edits = std::move(edits)});
            return std::forward<Self>(self);
        }
        template <typename Self> Self &&suggest(this Self &&self, std::string message, std::vector<Edit> edits = {}) {
            self.suggestions.push_back(Suggestion{.certain = false, .message = std::move(message), .edits = std::move(edits)});
            return std::forward<Self>(self);
        }
    };

    // Colours one line of source code. Set by the driver, because support/ can't use the lexer:
    // the lexer already depends on support/.
    using Highlighter = std::function<std::string(std::string_view line)>;

    class Diagnostics {
    public:
        ~Diagnostics() { flush(); }

        void report(Diagnostic diagnostic);                 // counts it; printed by flush()
        void error(std::string_view code, std::string message, std::optional<SourceLocation> at = std::nullopt);
        void warning(std::string_view code, std::string message, std::optional<SourceLocation> at = std::nullopt);
        void flush(); // prints everything reported so far to Stream::Err, sorted by position

        void set_highlighter(Highlighter highlighter) { highlighter_ = std::move(highlighter); }
        void clear(); // forgets everything reported so far, without printing it
        std::vector<Diagnostic> take(); // everything reported so far, which is then forgotten unprinted

        // Keeps a copy, for showing lines. Returns its copy of the name, which lives as long as this
        // object, so a SourceLocation can point at it.
        std::string_view add_source(std::string_view file, std::string_view text);
        std::string_view source(std::string_view file) const;           // empty if it was never added

        // "✖ build failed: 2 errors, 1 warning" or "▲ built with 1 warning"; nothing if there were none
        void print_summary() const;

        bool has_errors() const { return error_count_ > 0; }
        std::size_t error_count() const { return error_count_; }
        std::size_t warning_count() const { return warning_count_; }

    private:
        void print(const Diagnostic &diagnostic, std::string_view counter) const;

        std::vector<Diagnostic> pending_;
        std::map<std::string, std::string, std::less<>> sources_; // file name -> its text
        bool printed_any_ = false; // to put blank lines between diagnostics, but not before the first
        Highlighter highlighter_;                                 // empty means plain text
        std::size_t error_count_ = 0;
        std::size_t warning_count_ = 0;
    };

} // namespace eliz