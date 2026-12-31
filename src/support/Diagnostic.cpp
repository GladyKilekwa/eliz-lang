#include "support/Diagnostic.h"
#include "support/Console.h"
#include "support/Render.h"

#include <algorithm>
#include <format>
#include <print>
#include <tuple>
namespace eliz {
    const SourceLocation *Diagnostic::primary_location() const {
        for (const auto &label : labels)
            if (label.primary) return &label.location;
        return nullptr;
    }

    std::string_view Diagnostics::add_source(std::string_view file, std::string_view text) {
        const auto [stored, added] = sources_.insert_or_assign(std::string(file), std::string(text));
        return stored->first;
    }

    std::string_view Diagnostics::source(std::string_view file) const {
        const auto found = sources_.find(file);
        return found != sources_.end() ? std::string_view(found->second) : std::string_view();
    }

    void Diagnostics::clear() {
        pending_.clear();
        error_count_ = 0;
        warning_count_ = 0;
    }

    std::vector<Diagnostic> Diagnostics::take() {
        std::vector<Diagnostic> taken = std::move(pending_);
        clear();
        return taken;
    }

    void Diagnostics::report(Diagnostic diagnostic) {
        // The same message twice in one place says nothing new. It happens when a generic
        // function's body is checked once for each set of types.
        const auto is_same = [&](const Diagnostic &earlier) {
            const SourceLocation *a = earlier.primary_location();
            const SourceLocation *b = diagnostic.primary_location();
            const bool same_place = (!a && !b) || (a && b && a->file == b->file && a->line == b->line && a->column == b->column);
            return same_place && earlier.code == diagnostic.code && earlier.message == diagnostic.message;
        };
        if (std::ranges::any_of(pending_, is_same)) return;

        if (diagnostic.severity == Severity::Error) error_count_++;
        if (diagnostic.severity == Severity::Warning) warning_count_++;
        pending_.push_back(std::move(diagnostic));
    }

    // The messages arrive out of order; sorting puts them back in the order of the source.
    void Diagnostics::flush() {
        std::stable_sort(pending_.begin(), pending_.end(), [](const Diagnostic &a, const Diagnostic &b) {
            const auto *at_a = a.primary_location();
            const auto *at_b = b.primary_location();
            if (!at_a || !at_b) return !at_a && at_b; // ones without a place come first
            return std::tie(at_a->file, at_a->line, at_a->column) < std::tie(at_b->file, at_b->line, at_b->column);
        });
        // "2/8" only means something when there's more than one
        const std::size_t total = pending_.size();
        for (std::size_t i = 0; i < total; ++i) {
            std::string counter;
            if (total > 1) counter = std::format("{}/{}", i + 1, total);

            if (printed_any_) console::print(Stream::Err, "\n\n"); // two blank lines between boxes
            print(pending_[i], counter);
            printed_any_ = true;
        }
        pending_.clear();
    }

    void Diagnostics::print(const Diagnostic &diagnostic, std::string_view counter) const {
        const auto *at = diagnostic.primary_location();
        const auto text = at ? source(at->file) : std::string_view();
        // the highlighter knows Eliz, so other files, such as eliz.toml, are shown plain
        const bool is_eliz = at && at->file.ends_with(".elz");
        const Highlighter plain;
        console::print(Stream::Err, render(diagnostic, text, is_eliz ? highlighter_ : plain, counter));
    }

    void Diagnostics::print_summary() const {
        if (error_count_ == 0 && warning_count_ == 0) return;

        const auto count_of = [](std::size_t count, std::string_view word) {
            const std::string_view plural = count == 1 ? "" : "s";
            return std::format("{} {}{}", count, word, plural);
        };

        std::string counts;
        if (error_count_ > 0) counts = count_of(error_count_, "error");
        if (warning_count_ > 0) {
            if (!counts.empty()) counts += ", ";
            counts += count_of(warning_count_, "warning");
        }

        std::string summary;
        Colour colour = Colour::Yellow;
        if (error_count_ > 0) {
            summary = std::string(console::supports_unicode() ? "✖" : "x") + " build failed: " + counts;
            colour = Colour::Red;
        } else {
            summary = std::string(console::supports_unicode() ? "▲" : "!") + " built with " + counts;
        }
        if (printed_any_) console::print(Stream::Err, "\n");
        console::print(Stream::Err, console::colourise(summary, colour, TextStyle::Bold) + '\n');
    }

    namespace {
        Diagnostic simple(Severity severity, std::string_view code, std::string message, std::optional<SourceLocation> at) {
            Diagnostic diagnostic{.severity = severity, .code = code, .message = std::move(message)};
            if (at) diagnostic.labels.push_back(Label{.location = *at, .primary = true});
            return diagnostic;
        }
    } // namespace

    void Diagnostics::error(std::string_view code, std::string message, std::optional<SourceLocation> at) {
        report(simple(Severity::Error, code, std::move(message), at));
    }

    void Diagnostics::warning(std::string_view code, std::string message, std::optional<SourceLocation> at) {
        report(simple(Severity::Warning, code, std::move(message), at));
    }
} // namespace eliz