#include "format/Formatter.h"
#include "lexer/Lexer.h"
#include "support/Diagnostic.h"
#include <algorithm>
#include <vector>

namespace eliz::format {
    namespace {
        using Kind = TokenKind;

        struct Comment {
            int newlines_before = 0; // 0 means it's at the end of a line of code
            int spaces_before = 0;   // on its own line, before it
            std::string_view text;
        };

        // What's between two tokens: only whitespace and comments
        struct Gap {
            std::vector<Comment> comments;
            int newlines_after = 0; // after the last comment, or in the whole gap without one
            bool has_space = false; // any whitespace at all
        };

        Gap read_gap(std::string_view gap) {
            Gap result;
            int newlines = 0;
            int spaces = 0;
            for (std::size_t i = 0; i < gap.size(); ++i) {
                const char c = gap[i];
                if (c == '\n') {
                    ++newlines;
                    spaces = 0;
                    result.has_space = true;
                } else if (c == ' ' || c == '\t' || c == '\r') {
                    ++spaces;
                    result.has_space = true;
                } else { // a comment, to the end of its line
                    const std::size_t end = std::min(gap.find('\n', i), gap.size());
                    std::string_view text = gap.substr(i, end - i);
                    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) text.remove_suffix(1);
                    result.comments.push_back(Comment{.newlines_before = newlines, .spaces_before = spaces, .text = text});
                    newlines = 0;
                    spaces = 0;
                    i = end - 1;
                }
            }
            result.newlines_after = newlines;
            return result;
        }

        bool is_opener(Kind kind) { return kind == Kind::LParen || kind == Kind::LBracket || kind == Kind::LBrace; }
        bool is_closer(Kind kind) { return kind == Kind::RParen || kind == Kind::RBracket || kind == Kind::RBrace; }

        // Operators that always have a space on each side
        bool is_binary(Kind kind) {
            switch (kind) {
                case Kind::Plus: case Kind::Minus: case Kind::Star: case Kind::Slash: case Kind::Percent:
                case Kind::Caret: case Kind::Pipe: case Kind::Amp: case Kind::LtLt:
                case Kind::EqEq: case Kind::BangEq: case Kind::LtEq: case Kind::GtEq: case Kind::AmpAmp: case Kind::PipePipe:
                case Kind::Eq: case Kind::PlusEq: case Kind::MinusEq: case Kind::StarEq: case Kind::SlashEq:
                case Kind::PercentEq: case Kind::AmpEq: case Kind::PipeEq: case Kind::CaretEq: case Kind::LtLtEq: case Kind::GtGtEq:
                    return true;
                default:
                    return false;
            }
        }

        bool can_be_unary(Kind kind) {
            return kind == Kind::Minus || kind == Kind::Star || kind == Kind::Amp || kind == Kind::Bang || kind == Kind::Tilde;
        }

        // A value just ended, so a - or * after it is binary: a - b, but -b after (, = or return
        bool ends_value(const Token &token) {
            switch (token.kind) {
                case Kind::Identifier: return token.text != "with" && token.text != "by"; // with &total, by -2
                case Kind::Integer: case Kind::Float: case Kind::String: case Kind::FString: case Kind::Char:
                case Kind::True: case Kind::False: case Kind::Null:
                case Kind::RParen: case Kind::RBracket: case Kind::RBrace:
                    return true;
                default:
                    return false;
            }
        }

        bool is_literal(Kind kind) {
            return kind == Kind::Integer || kind == Kind::Float || kind == Kind::String || kind == Kind::FString || kind == Kind::Char ||
                   kind == Kind::True || kind == Kind::False || kind == Kind::Null;
        }

        // List<T> and a < b are spelt alike. It's a comparison for sure when a literal is next to it,
        // or a < comes after a ): no type's arguments do that. Otherwise the spacing as written stays.
        bool is_comparison(const Token &token, const Token *before, const Token *after) {
            if (token.kind != Kind::Lt && token.kind != Kind::Gt) return false;
            if ((before && is_literal(before->kind)) || (after && is_literal(after->kind))) return true;
            return token.kind == Kind::Lt && before && (before->kind == Kind::RParen || before->kind == Kind::RBracket);
        }

        // A line ending in one of these carries on below: a +, a =, a .
        bool expects_more(Kind kind) {
            return (is_binary(kind) && kind != Kind::Star && kind != Kind::Amp) || kind == Kind::Dot || kind == Kind::ColonColon;
        }

        // A line starting with one of these carries on the line above: .map(...), && done
        bool carries_on(Kind kind) {
            return kind == Kind::Dot || kind == Kind::AmpAmp || kind == Kind::PipePipe || kind == Kind::Pipe || kind == Kind::Plus ||
                   kind == Kind::Slash || kind == Kind::Percent || kind == Kind::EqEq || kind == Kind::BangEq;
        }

        // Whether two tokens on one line have a space between them. Where the same spelling means
        // different things, the space as written stays: List<T> against a < b, {1, 2} against { x: 1 }
        bool space_between(const Token &before, bool before_is_unary, bool before_compares, const Token &token, bool token_compares,
                           bool written_with_space) {
            const Kind a = before.kind;
            const Kind b = token.kind;
            if (before_is_unary) return false;
            if (before_compares || token_compares) return true;
            if (b == Kind::RParen || b == Kind::RBracket || b == Kind::Comma || b == Kind::Semicolon || b == Kind::Dot ||
                b == Kind::ColonColon || b == Kind::Colon || b == Kind::DotDot || b == Kind::DotDotEq)
                return false;
            if (a == Kind::LParen || a == Kind::LBracket || a == Kind::Dot || a == Kind::ColonColon || a == Kind::At ||
                a == Kind::Hash || a == Kind::DotDot || a == Kind::DotDotEq || a == Kind::Ellipsis)
                return false;
            // < > and braces mean more than one thing, so they keep their spacing as written
            if (a == Kind::Lt || a == Kind::Gt || a == Kind::GtGt || a == Kind::Question || b == Kind::Lt || b == Kind::Gt ||
                b == Kind::GtGt || b == Kind::Question || a == Kind::LBrace || b == Kind::RBrace || a == Kind::RBracket)
                return written_with_space;
            if (b == Kind::Bang && ends_value(before)) return written_with_space; // max!<i64>(3, 9)
            if (b == Kind::LParen)
                return !(a == Kind::Identifier || a == Kind::RParen || a == Kind::RBracket || a == Kind::Funct || a == Kind::Sizeof);
            if (b == Kind::LBracket && (a == Kind::Identifier || a == Kind::RParen || a == Kind::RBracket || a == Kind::String)) return false;
            return true; // after , : ; and around operators and words
        }

        struct Opener {
            Kind kind;
            int indent; // of the line it's on: its closer goes back to it
        };

        class Writer {
        public:
            std::string finish() {
                trim_line_end();
                while (!out_.empty() && out_.back() == '\n') out_.pop_back();
                if (!out_.empty()) out_ += '\n';
                return std::move(out_);
            }

            // Ends the line, keeping a blank line if there was one, but none at the start of the
            // file, just inside a { or just before a }
            void break_line(int newlines, bool before_closer) {
                if (out_.empty()) return;
                trim_line_end();
                const bool after_opener = last_kind_ && is_opener(*last_kind_) && !last_was_comment_;
                const int wanted = (after_opener || before_closer) ? 1 : std::clamp(newlines, 1, 2);
                out_.append(static_cast<std::size_t>(wanted), '\n');
                at_line_start_ = true;
            }

            void indent(int levels) {
                out_.append(static_cast<std::size_t>(std::max(levels, 0)) * 4, ' ');
                line_indent_ = levels;
            }

            void comment(std::string_view text, int spaces_before) {
                if (!at_line_start_) out_.append(static_cast<std::size_t>(std::max(spaces_before, 1)), ' ');
                out_ += text;
                at_line_start_ = false;
                last_was_comment_ = true;
            }

            void token(const Token &token, bool space) {
                if (!at_line_start_ && space) out_ += ' ';
                out_ += token.text;
                at_line_start_ = false;
                last_kind_ = token.kind;
                last_was_comment_ = false;
            }

            bool at_line_start() const { return at_line_start_ || out_.empty(); }
            int line_indent() const { return line_indent_; }

        private:
            void trim_line_end() {
                while (!out_.empty() && (out_.back() == ' ' || out_.back() == '\t')) out_.pop_back();
            }

            std::string out_;
            bool at_line_start_ = true;
            bool last_was_comment_ = false;
            std::optional<Kind> last_kind_;
            int line_indent_ = 0;
        };

        std::size_t offset_in(std::string_view text, const Token &token) {
            if (token.kind == Kind::EndOfFile || token.text.data() == nullptr) return text.size();
            return static_cast<std::size_t>(token.text.data() - text.data());
        }

        std::optional<std::vector<Token>> tokens_of(std::string_view text) {
            Diagnostics ignored;
            Lexer lexer(text, "", ignored);
            std::vector<Token> tokens = lexer.tokenise();
            const bool lexed = !ignored.has_errors();
            ignored.clear();
            if (!lexed) return std::nullopt;
            return tokens;
        }

        // Every token and comment, as written: formatting must give back the same ones
        std::vector<std::string_view> words_of(std::string_view text, const std::vector<Token> &tokens) {
            std::vector<std::string_view> words;
            std::size_t end = 0;
            for (const Token &token : tokens) {
                const std::size_t start = offset_in(text, token);
                for (const Comment &comment : read_gap(text.substr(end, start - end)).comments) words.push_back(comment.text);
                if (token.kind != Kind::EndOfFile) words.push_back(token.text);
                end = start + token.text.size();
            }
            return words;
        }
    } // namespace

    std::optional<std::string> format_source(std::string_view text) {
        const auto tokens = tokens_of(text);
        if (!tokens) return std::nullopt;

        Writer writer;
        std::vector<Opener> open;
        std::size_t end_of_last = 0;
        const Token *last = nullptr;        // the token written last
        bool last_is_unary = false;
        bool last_compares = false;

        // A line's indent: one more than the line its innermost bracket opened on, and one more
        // again when it carries on the line above. A closer lines up with the line it opened on.
        const auto indent_for = [&](const Token &token) {
            if (is_closer(token.kind)) return open.empty() ? 0 : open.back().indent;
            int indent = open.empty() ? 0 : open.back().indent + 1;
            if (last && (expects_more(last->kind) || carries_on(token.kind))) ++indent;
            return indent;
        };

        for (std::size_t i = 0; i < tokens->size(); ++i) {
            const Token &token = (*tokens)[i];
            const Token *after = i + 1 < tokens->size() ? &(*tokens)[i + 1] : nullptr;
            const std::size_t start = offset_in(text, token);
            const Gap gap = read_gap(text.substr(end_of_last, start - end_of_last));
            end_of_last = start + token.text.size();

            for (const Comment &comment : gap.comments) {
                if (comment.newlines_before > 0 || writer.at_line_start()) {
                    writer.break_line(comment.newlines_before, false);
                    // a comment above a } belongs to what's inside it
                    const int inside = open.empty() ? 0 : open.back().indent + 1;
                    writer.indent(is_closer(token.kind) ? inside : (token.kind == Kind::EndOfFile ? 0 : indent_for(token)));
                }
                writer.comment(comment.text, comment.spaces_before);
            }
            if (token.kind == Kind::EndOfFile) break;

            const bool new_line = gap.newlines_after > 0 || writer.at_line_start();
            if (new_line) {
                writer.break_line(gap.newlines_after, is_closer(token.kind));
                writer.indent(indent_for(token));
            }
            const bool unary = can_be_unary(token.kind) && (new_line || !last || !ends_value(*last));
            const bool compares = is_comparison(token, last, after);
            const bool space = !new_line && last && space_between(*last, last_is_unary, last_compares, token, compares, gap.has_space);
            writer.token(token, space);

            if (is_closer(token.kind) && !open.empty()) open.pop_back();
            if (is_opener(token.kind)) open.push_back(Opener{.kind = token.kind, .indent = writer.line_indent()});
            last = &token;
            last_is_unary = unary;
            last_compares = compares;
        }

        std::string formatted = writer.finish();

        // Only whitespace may change: anything else means a rule here is wrong, so it's left as it was
        const auto again = tokens_of(formatted);
        if (!again || words_of(formatted, *again) != words_of(text, *tokens)) return std::nullopt;
        return formatted;
    }
} // namespace eliz::format
