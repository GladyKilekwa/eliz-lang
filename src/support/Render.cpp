#include "support/Render.h"
#include "support/Console.h"

#include <algorithm>
#include <format>
#include <map>
#include <utility>
#include <vector>

namespace eliz {
    namespace {
        constexpr std::size_t tab_width = 4;
        constexpr std::size_t header_width = 80; // the location is pushed right to this column

        struct Look {
            std::string_view glyph;
            Colour colour;
        };

        Look look_of(Severity severity) {
            switch (severity) {
                case Severity::Error: return {"✖", Colour::Red};
                case Severity::Warning: return {"▲", Colour::Yellow};
                case Severity::Note: return {"●", Colour::Blue};
            }
            return {"●", Colour::Default};
        }

        const Label *primary_label(const Diagnostic &diagnostic) {
            for (const auto &label : diagnostic.labels)
                if (label.primary) return &label;
            return nullptr;
        }

        // A 1-based line without its line ending; empty if the file is shorter.
        std::string_view line_text(std::string_view source, std::uint32_t line) {
            std::size_t start = 0;
            for (std::uint32_t i = 1; i < line; ++i) {
                start = source.find('\n', start);
                if (start == std::string_view::npos) return {};
                ++start;
            }
            const auto end = source.find('\n', start);
            auto text = source.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start);
            if (text.ends_with('\r')) text.remove_suffix(1);
            return text;
        }

        // Terminal columns, not bytes: a tab is drawn as 4 spaces, and a UTF-8 character counts
        // once however many bytes it takes. Wide characters (CJK, emoji) are still counted as 1.
        std::size_t display_width(std::string_view text) {
            std::size_t width = 0;
            for (const unsigned char c : text) {
                if (c == '\t')
                    width += tab_width;
                else if ((c >> 6) != 0b10) // 10xxxxxx continues a character, so it adds no column
                    ++width;
            }
            return width;
        }

        std::string expand_tabs(std::string_view text) {
            std::string out;
            for (const char c : text) {
                if (c == '\t')
                    out.append(tab_width, ' ');
                else
                    out += c;
            }
            return out;
        }

        // std::string(n, c) can only repeat one byte, and "━" is three.
        std::string repeat(std::string_view piece, std::size_t times) {
            std::string out;
            out.reserve(piece.size() * times);
            for (std::size_t i = 0; i < times; ++i) out += piece;
            return out;
        }

        struct ByteRange {
            std::size_t start;
            std::size_t end;
        };

        // The bytes of line that location covers, clamped so a bad location can't read past the line.
        ByteRange byte_range(const SourceLocation &location, std::string_view line) {
            std::size_t start = 0;
            if (location.column > 0) start = location.column - 1; // columns are 1-based
            start = std::min(start, line.size());
            const std::size_t end = std::min<std::size_t>(start + location.length, line.size());
            return {start, end};
        }

        // The lines a suggestion changes, as a "- before" and a "+ after" row each, with the removed
        // text red and the new text green. Only edits in this file are shown.
        std::vector<std::string> diff_rows(const Suggestion &suggestion, std::string_view file, std::string_view source) {
            if (source.empty()) return {};

            std::map<std::uint32_t, std::vector<const Edit *>> edits_by_line; // a map keeps the lines in order
            for (const auto &edit : suggestion.edits)
                if (edit.location.file == file) edits_by_line[edit.location.line].push_back(&edit);
            if (edits_by_line.empty()) return {};

            const std::uint32_t last_line = edits_by_line.rbegin()->first;
            const std::size_t number_width = std::to_string(last_line).size();

            std::vector<std::string> rows;
            for (auto &[number, edits] : edits_by_line) {
                std::ranges::sort(edits, {}, [](const Edit *edit) { return edit->location.column; });
                const auto line = line_text(source, number);

                // walk the line left to right: unchanged text goes to both rows, the edited bytes differ
                std::string before;
                std::string after;
                bool removes_anything = false;
                std::size_t copied_up_to = 0;
                for (const Edit *edit : edits) {
                    const auto [start, end] = byte_range(edit->location, line);
                    if (start < copied_up_to) continue; // overlaps the edit before it

                    const auto unchanged = expand_tabs(line.substr(copied_up_to, start - copied_up_to));
                    before += unchanged;
                    after += unchanged;

                    before += console::colourise(expand_tabs(line.substr(start, end - start)), Colour::Red);
                    after += console::colourise(edit->replacement, Colour::Green);
                    if (end > start) removes_anything = true;
                    copied_up_to = end;
                }
                const auto rest_of_line = expand_tabs(line.substr(copied_up_to));
                before += rest_of_line;
                after += rest_of_line;

                const auto number_column = console::colourise(std::format("{:>{}} │", number, number_width), Colour::BrightBlack);
                if (removes_anything) // a pure insertion has nothing to show as removed
                    rows.push_back(number_column + " " + console::colourise("-", Colour::Red) + " " + before);
                rows.push_back(number_column + " " + console::colourise("+", Colour::Green) + " " + after);
            }
            return rows;
        }

        // One line under the snippet ("why: ...", "fix: ..."), with the rows drawn below it.
        struct TrailerLine {
            std::string text;
            std::vector<std::string> rows;
        };
    } // namespace

    std::string render(const Diagnostic &diagnostic, std::string_view source, const Highlighter &highlighter) {
        const auto [glyph, colour] = look_of(diagnostic.severity);
        const Label *primary = primary_label(diagnostic);

        // ✖ message [code]                                   file:line:col
        std::string out = console::colourise(glyph, colour, TextStyle::Bold) + " " +
                          console::colourise(diagnostic.message, Colour::Default, TextStyle::Bold);
        std::size_t used = 2 + display_width(diagnostic.message);
        if (!diagnostic.code.empty()) {
            out += console::colourise(std::format(" [{}]", diagnostic.code), Colour::BrightBlack);
            used += 3 + diagnostic.code.size();
        }
        if (primary) {
            std::size_t padding = 2; // at least this much, even after a long message
            if (used + padding < header_width) padding = header_width - used;
            out += std::string(padding, ' ');

            const auto &at = primary->location;
            out += console::colourise(std::format("{}:{}:{}", at.file, at.line, at.column), Colour::BrightBlack);
        }
        out += '\n';

        // why:, then every fix:, then every try:
        std::string_view file;
        if (primary) file = primary->location.file;

        std::vector<TrailerLine> trailer;
        if (!diagnostic.why.empty())
            trailer.push_back({.text = console::colourise("why: ", Colour::BrightBlack) + diagnostic.why});
        const auto add_suggestions = [&](bool certain, std::string_view prefix, Colour prefix_colour) {
            for (const auto &suggestion : diagnostic.suggestions)
                if (suggestion.certain == certain)
                    trailer.push_back({.text = console::colourise(prefix, prefix_colour) + suggestion.message,
                                       .rows = diff_rows(suggestion, file, source)});
        };
        add_suggestions(true, "fix: ", Colour::Green);
        add_suggestions(false, "try: ", Colour::Cyan);

        // each trailer line starts with "├ ", except the last, which closes the box with "╰ "
        const auto close = [&] {
            if (trailer.empty()) return console::colourise("╰─", colour) + '\n';

            std::string lines;
            for (std::size_t i = 0; i < trailer.size(); ++i) {
                const bool is_last = i == trailer.size() - 1;
                lines += console::colourise(is_last ? "╰ " : "├ ", colour) + trailer[i].text + '\n';

                // under the last line the box is already closed, so its rows get no bar
                const std::string row_prefix = is_last ? "  " : console::colourise("│", colour) + " ";
                for (const auto &row : trailer[i].rows) lines += row_prefix + row + '\n';
            }
            return lines;
        };

        if (!primary || source.empty()) {
            if (!trailer.empty()) out += close();
            return out;
        }

        // only places in the same file as the problem; sorted top to bottom, left to right
        std::vector<const Label *> shown;
        for (const auto &label : diagnostic.labels)
            if (label.location.file == file) shown.push_back(&label);
        std::ranges::stable_sort(shown, {}, [](const Label *label) {
            return std::pair(label->location.line, label->location.column);
        });

        // every gutter is as wide as the biggest line number, so the inner bars line up
        const std::size_t number_width = std::to_string(shown.back()->location.line).size();

        // "│ 14 │ ": the outer bar in the severity's colour, the line number and inner bar dimmed
        const auto bar = console::colourise("│", colour);
        const auto gutter = [&](std::string_view label) {
            return bar + " " + console::colourise(std::format("{:>{}} │", label, number_width), Colour::BrightBlack) + " ";
        };

        const auto source_row = [&](std::uint32_t number) {
            const auto line = line_text(source, number);
            std::string code(line);
            if (highlighter) code = highlighter(line);
            return gutter(std::to_string(number)) + expand_tabs(code) + '\n'; // colour codes contain no tabs
        };

        // ━━━ under the problem, ─── under related places
        const auto underline_row = [&](const Label &label) {
            const auto line = line_text(source, label.location.line);
            const auto [start, end] = byte_range(label.location, line);
            const std::size_t indent = display_width(line.substr(0, start));
            const std::size_t width = std::max<std::size_t>(1, display_width(line.substr(start, end - start)));

            std::string mark = repeat(label.primary ? "━" : "─", width);
            if (!label.message.empty()) mark += " " + label.message;
            const Colour mark_colour = label.primary ? colour : Colour::Blue;
            return gutter("") + std::string(indent, ' ') + console::colourise(mark, mark_colour) + '\n';
        };

        out += bar + '\n';
        std::uint32_t previous = 0; // the last line shown; 0 before the first
        for (const Label *label : shown) {
            const auto number = label->location.line;
            if (number != previous) {
                if (previous != 0 && number - previous == 2)
                    out += source_row(previous + 1); // one line apart: showing it beats a ⋮
                else if (previous != 0 && number - previous > 2)
                    out += gutter("⋮") + '\n';
                out += source_row(number);
                previous = number;
            }
            out += underline_row(*label);
        }
        if (!trailer.empty()) out += bar + '\n';
        out += close();
        return out;
    }
} // namespace eliz
