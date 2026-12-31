#include "support/Render.h"
#include "support/Console.h"

#include <algorithm>
#include <format>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

namespace eliz {
    namespace {
        constexpr std::size_t tab_width = 4;
        constexpr std::size_t header_width = 80; // the location is pushed right to this column

        struct Look {
            std::string_view badge; // shown inverted: white on red, black on yellow
            std::string_view plain; // the same without colour, as [error]
            Colour colour;
        };

        Look look_of(Severity severity) {
            switch (severity) {
                case Severity::Error: return {" ERROR ", "[error]", Colour::Red};
                case Severity::Warning: return {" WARN ", "[warning]", Colour::Yellow};
                case Severity::Note: return {" NOTE ", "[note]", Colour::Blue};
            }
            return {" NOTE ", "[note]", Colour::Default};
        }

        // Every drawing character, so the whole box can switch to plain ASCII on terminals that
        // can't show Unicode. Each pair takes the same number of columns.
        struct Glyphs {
            std::string_view open;       // ╭─  starts the box
            std::string_view bar;        // │   down the left side, and between line number and code
            std::string_view branch;     // ├   a trailer line that isn't the last
            std::string_view close;      // ╰   the last trailer line
            std::string_view close_bare; // ╰─  the end when there are no trailer lines
            std::string_view problem;    // ━   under the problem
            std::string_view related;    // ─   under related places
            std::string_view skipped;    // ⋮   lines left out
        };

        constexpr Glyphs unicode_glyphs{"╭─", "│", "├", "╰", "╰─", "━", "─", "⋮"};
        constexpr Glyphs ascii_glyphs{",-", "|", "|", "`", "`-", "^", "-", ":"};

        const Glyphs &glyphs() {
            if (console::supports_unicode()) return unicode_glyphs;
            return ascii_glyphs;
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
                // Without colour nothing shows which part changed, so a row of ^ under it does.
                std::string before_marks;
                std::string after_marks;
                bool removes_anything = false;
                std::size_t copied_up_to = 0;
                for (const Edit *edit : edits) {
                    const auto [start, end] = byte_range(edit->location, line);
                    if (start < copied_up_to) continue; // overlaps the edit before it

                    const auto unchanged = expand_tabs(line.substr(copied_up_to, start - copied_up_to));
                    before += unchanged;
                    after += unchanged;
                    before_marks += std::string(display_width(unchanged), ' ');
                    after_marks += std::string(display_width(unchanged), ' ');

                    const auto removed = expand_tabs(line.substr(start, end - start));
                    before += console::colourise(removed, Colour::Red);
                    after += console::colourise(edit->replacement, Colour::Green);
                    before_marks += std::string(display_width(removed), '^');
                    after_marks += std::string(display_width(edit->replacement), '^');
                    if (end > start) removes_anything = true;
                    copied_up_to = end;
                }
                const auto rest_of_line = expand_tabs(line.substr(copied_up_to));
                before += rest_of_line;
                after += rest_of_line;

                const auto bar = glyphs().bar;
                const auto number_column = console::colourise(std::format("{:>{}} {}", number, number_width, bar), Colour::BrightBlack);
                const auto blank_column = console::colourise(std::format("{:>{}} {}", "", number_width, bar), Colour::BrightBlack);
                const bool show_marks = !console::supports_colour(Stream::Err);

                if (removes_anything) { // a pure insertion has nothing to show as removed
                    rows.push_back(number_column + " " + console::colourise("-", Colour::Red) + " " + before);
                    if (show_marks) rows.push_back(blank_column + "   " + before_marks);
                }
                rows.push_back(number_column + " " + console::colourise("+", Colour::Green) + " " + after);
                if (show_marks && after_marks.find('^') != std::string::npos)
                    rows.push_back(blank_column + "   " + after_marks);
            }
            return rows;
        }

        // One line under the snippet ("why: ...", "fix: ..."), with the rows drawn below it.
        struct TrailerLine {
            std::string text;
            std::vector<std::string> rows;
        };
    } // namespace

    std::string render(const Diagnostic &diagnostic, std::string_view source, const Highlighter &highlighter,
                       std::string_view counter) {
        const Look look = look_of(diagnostic.severity);
        const Colour colour = look.colour;
        const Glyphs &draw = glyphs();
        const Label *primary = primary_label(diagnostic);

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

        // ╭─ ✖ message [code]                                file:line:col
        // The ╭─ opens a box that ╰ closes, so each diagnostic is clearly its own block. A
        // diagnostic with nothing under its header is a single line and needs no box.
        const bool has_snippet = primary && !source.empty();
        const bool has_body = has_snippet || !trailer.empty();

        std::string out;
        std::size_t used = 0; // columns taken so far, to push the location to the right
        if (has_body) {
            out += console::colourise(std::string(draw.open) + " ", colour);
            used += 3;
        }
        // without colour an inverted badge would be invisible, so use the plain form instead
        if (console::supports_colour(Stream::Err)) {
            out += console::colourise(look.badge, colour, TextStyle::Inverse);
            used += look.badge.size();
        } else {
            out += look.plain;
            used += look.plain.size();
        }
        out += " ";
        used += 1;

        if (!counter.empty()) {
            out += console::colourise(counter, Colour::BrightBlack) + "  ";
            used += counter.size() + 2;
        }

        out += console::colourise(diagnostic.message, Colour::Default, TextStyle::Bold);
        used += display_width(diagnostic.message);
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

        // each trailer line starts with "├ ", except the last, which closes the box with "╰ "
        const auto close = [&] {
            if (trailer.empty()) return console::colourise(draw.close_bare, colour) + '\n';

            std::string lines;
            for (std::size_t i = 0; i < trailer.size(); ++i) {
                const bool is_last = i == trailer.size() - 1;
                const std::string_view corner = is_last ? draw.close : draw.branch;
                lines += console::colourise(std::string(corner) + " ", colour) + trailer[i].text + '\n';

                // under the last line the box is already closed, so its rows get no bar
                const std::string row_prefix = is_last ? "  " : console::colourise(draw.bar, colour) + " ";
                for (const auto &row : trailer[i].rows) lines += row_prefix + row + '\n';
            }
            return lines;
        };

        if (!primary || source.empty()) {
            if (!trailer.empty()) out += close();
            return out;
        }

        // Only places in the same file as the problem, sorted top to bottom. On a line with several,
        // the problem's underline goes first, right under the code, then the others left to right.
        std::vector<const Label *> shown;
        for (const auto &label : diagnostic.labels)
            if (label.location.file == file) shown.push_back(&label);
        std::ranges::stable_sort(shown, {}, [](const Label *label) {
            const bool comes_later = !label->primary;
            return std::tuple(label->location.line, comes_later, label->location.column);
        });

        // every gutter is as wide as the biggest line number, so the inner bars line up
        const std::size_t number_width = std::to_string(shown.back()->location.line).size();

        // "│ 14 │ ": the outer bar in the severity's colour, the line number and inner bar dimmed
        const auto bar = console::colourise(draw.bar, colour);
        const auto gutter = [&](std::string_view label) {
            const auto number_column = std::format("{:>{}} {}", label, number_width, draw.bar);
            return bar + " " + console::colourise(number_column, Colour::BrightBlack) + " ";
        };

        const auto source_row = [&](std::uint32_t number) {
            const auto line = line_text(source, number);
            std::string code(line);
            if (highlighter) code = highlighter(line);
            return gutter(std::to_string(number)) + expand_tabs(code) + '\n'; // colour codes contain no tabs
        };

        // ━━━ under the problem, ─── under related places (^^^ and --- in ASCII)
        const auto underline_row = [&](const Label &label) {
            const auto line = line_text(source, label.location.line);
            const auto [start, end] = byte_range(label.location, line);
            const std::size_t indent = display_width(line.substr(0, start));
            const std::size_t width = std::max<std::size_t>(1, display_width(line.substr(start, end - start)));

            std::string mark = repeat(label.primary ? draw.problem : draw.related, width);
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
                    out += gutter(draw.skipped) + '\n';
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
