#include "lexer/Lexer.h"

#include <format>
#include <unordered_map>

namespace eliz {
    namespace {
        const std::unordered_map<std::string_view, TokenKind> keywords{
            {"module", TokenKind::Module},     {"import", TokenKind::Import}, {"alias", TokenKind::Alias},
            {"struct", TokenKind::Struct},     {"extend", TokenKind::Extend}, {"interface", TokenKind::Interface},
            {"pub", TokenKind::Pub},           {"as", TokenKind::As},         {"global", TokenKind::Global},
            {"var", TokenKind::Var},
            {"const", TokenKind::Const},       {"funct", TokenKind::Funct},   {"return", TokenKind::Return},
            {"if", TokenKind::If},             {"else", TokenKind::Else},     {"while", TokenKind::While},
            {"for", TokenKind::For},           {"in", TokenKind::In},
            {"switch", TokenKind::Switch},     {"case", TokenKind::Case},     {"enum", TokenKind::Enum},
            {"is", TokenKind::Is},             {"fails", TokenKind::Fails},   {"fail", TokenKind::Fail},
            {"try", TokenKind::Try},
            {"break", TokenKind::Break},       {"continue", TokenKind::Continue}, {"defer", TokenKind::Defer},
            {"sizeof", TokenKind::Sizeof},     {"true", TokenKind::True},     {"false", TokenKind::False},
            {"null", TokenKind::Null},
        };

        bool is_identifier_start(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
        bool is_identifier_char(char c) { return is_identifier_start(c) || (c >= '0' && c <= '9'); }
        bool is_decimal_digit(char c) { return c >= '0' && c <= '9'; }

        // UTF-8 stores a code point in 1 to 4 bytes; the first byte says how many.
        std::size_t utf8_sequence_length(unsigned char lead) {
            if (lead < 0x80) return 1;          // 0xxxxxxx: ASCII
            if ((lead >> 5) == 0b110) return 2;  // 110xxxxx
            if ((lead >> 4) == 0b1110) return 3; // 1110xxxx
            if ((lead >> 3) == 0b11110) return 4; // 11110xxx
            return 0;                            // not a valid first byte
        }

        bool is_one_code_point(std::string_view text) {
            if (text.empty() || text.size() != utf8_sequence_length(text[0]))
                return false;
            for (std::size_t i = 1; i < text.size(); ++i)
                if ((static_cast<unsigned char>(text[i]) >> 6) != 0b10) // every following byte is 10xxxxxx
                    return false;
            return true;
        }

        bool is_digit_in_base(char c, int base) {
            switch (base) {
                case 2: return c == '0' || c == '1';
                case 16: return is_decimal_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
                default: return is_decimal_digit(c);
            }
        }
    } // namespace

    Lexer::Lexer(std::string_view source, std::string_view file, Diagnostics &diags)
        : source_(source), file_(file), diags_(diags) {}

    Lexer::Lexer(std::string_view source, SourceLocation start, Diagnostics &diags)
        : source_(source), file_(start.file), diags_(diags), line_(start.line), column_(start.column) {}

    std::vector<Token> Lexer::tokenise() {
        std::vector<Token> tokens;
        bool newline_before = false;

        auto at_end = [&] { return pos_ >= source_.size(); };

        // '\0' past the end, so nothing reads out of bounds
        auto peek = [&](std::size_t ahead = 0) { return pos_ + ahead < source_.size() ? source_[pos_ + ahead] : '\0'; };

        auto advance = [&] {
            const char c = source_[pos_++];
            if (c == '\n') {
                ++line_;
                column_ = 1;
            } else {
                ++column_;
            }
            return c;
        };

        auto match = [&](char expected) {
            if (peek() != expected)
                return false;
            advance();
            return true;
        };

        auto skip_whitespace_and_comments = [&] {
            while (!at_end()) {
                const char c = peek();
                if (c == '\n') {
                    newline_before = true;
                    advance();
                } else if (c == ' ' || c == '\t' || c == '\r') {
                    advance();
                } else if (c == '/' && peek(1) == '/') {
                    while (!at_end() && peek() != '\n')
                        advance();
                } else {
                    break;
                }
            }
        };

        // where, stretched to cover everything read since start
        auto span = [&](std::size_t start, SourceLocation where) {
            where.length = static_cast<std::uint32_t>(pos_ - start);
            return where;
        };

        auto add = [&](TokenKind kind, std::size_t start, SourceLocation where) {
            tokens.push_back(Token{
                .kind = kind,
                .text = source_.substr(start, pos_ - start),
                .location = span(start, where),
                .newline_before = newline_before,
            });
            newline_before = false;
        };

        // 42, 0xFF, 0b1010, 0d99, 1_000_000, 3.141_592. The first digit is already taken.
        auto lex_number = [&](char first, std::size_t start, SourceLocation where) {
            int base = 10;
            bool has_digits = true;
            if (first == '0' && (peek() == 'x' || peek() == 'b' || peek() == 'd')) {
                const char prefix = advance();
                base = prefix == 'x' ? 16 : prefix == 'b' ? 2 : 10;
                has_digits = false;
            }

            // Take every letter, digit and '_' so "0b102" or "12abc" become one bad number, not a number
            // followed by an identifier.
            char bad_digit = '\0';
            char last = first;
            // 1e18, 2.5e-3, 6E+23: an e followed by digits starts an exponent, not a bad digit
            // in pair.0.1 the numbers are positions, so 0.1 isn't a float
            const bool is_position = !tokens.empty() && tokens.back().kind == TokenKind::Dot;
            auto at_exponent = [&] {
                if (is_position) return false;
                if (base != 10 || (peek() != 'e' && peek() != 'E')) return false;
                if (is_decimal_digit(peek(1))) return true;
                return (peek(1) == '+' || peek(1) == '-') && is_decimal_digit(peek(2));
            };
            auto take_digits = [&](int digits_base) {
                while (is_identifier_char(peek()) && !at_exponent()) {
                    last = advance();
                    if (last == '_')
                        continue;
                    if (is_digit_in_base(last, digits_base))
                        has_digits = true;
                    else if (bad_digit == '\0')
                        bad_digit = last;
                }
            };
            take_digits(base);

            bool is_float = false;
            if (base == 10 && !is_position && peek() == '.' && is_decimal_digit(peek(1))) {
                advance();
                is_float = true;
                take_digits(10);
            }
            if (at_exponent()) {
                advance(); // the e
                if (peek() == '+' || peek() == '-') advance();
                is_float = true;
                take_digits(10);
            }

            const auto text = source_.substr(start, pos_ - start);
            if (!has_digits) {
                diags_.error("bad-number", std::format("Expected digits after '{}'", text), span(start, where));
                add(TokenKind::Error, start, where);
            } else if (bad_digit != '\0') {
                diags_.error("bad-number", std::format("Invalid digit '{}' in number '{}'", bad_digit, text), span(start, where));
                add(TokenKind::Error, start, where);
            } else if (last == '_') {
                diags_.error("bad-number", std::format("Number '{}' can't end with '_'", text), span(start, where));
                add(TokenKind::Error, start, where);
            } else {
                add(is_float ? TokenKind::Float : TokenKind::Integer, start, where);
            }
        };

        // "text" and 'c'. The opening quote is already taken. The token keeps the quotes and the
        // escapes as written; turning "\n" into a real newline happens later.
        auto lex_quoted = [&](char quote, std::size_t start, SourceLocation where) {
            const bool is_char = quote == '\'';

            while (!at_end() && peek() != quote && peek() != '\n') {
                const std::size_t escape_start = pos_;
                const SourceLocation escape_at{.file = file_, .line = line_, .column = column_};
                if (advance() != '\\')
                    continue;
                if (at_end() || peek() == '\n')
                    break;
                const char escaped = advance();
                if (escaped != 'n' && escaped != 't' && escaped != 'r' && escaped != '0' && escaped != '\\' &&
                    escaped != '\'' && escaped != '"')
                    diags_.error("unknown-escape", std::format("Unknown escape '\\{}'", escaped), span(escape_start, escape_at));
            }

            if (peek() != quote) {
                diags_.error("unclosed-quote", is_char ? "Missing closing ' in character" : "Missing closing \" in string",
                             span(start, where));
                add(TokenKind::Error, start, where);
                return;
            }
            advance();

            if (is_char) {
                const auto inside = source_.substr(start + 1, pos_ - start - 2);
                const bool one_char = (inside.size() == 2 && inside[0] == '\\') ||
                                      (!inside.empty() && inside[0] != '\\' && is_one_code_point(inside));
                if (!one_char) {
                    diags_.error("bad-character-literal", inside.empty() ? "Empty character ''" : "A character holds exactly one character",
                                 span(start, where));
                    add(TokenKind::Error, start, where);
                    return;
                }
            }
            add(is_char ? TokenKind::Char : TokenKind::String, start, where);
        };

        // f"sum is {a + b}". The f and the opening quote are already taken. Only the end is found
        // here; the parser splits it into text and values. Inside { }, quotes and braces belong to
        // the code there, as in f"{greet("you")}", so they're skipped over.
        auto lex_format_string = [&](std::size_t start, SourceLocation where) {
            int depth = 0;
            while (!at_end() && peek() != '\n') {
                const char c = peek();
                if (depth == 0 && c == '"') break;

                if (depth == 0 && c == '\\') {
                    advance();
                    if (!at_end() && peek() != '\n') advance(); // \" doesn't end it; the parser checks the escape
                } else if (c == '{' && depth == 0 && peek(1) == '{') {
                    advance(); // {{ is a { in the text
                    advance();
                } else if (c == '{') {
                    ++depth;
                    advance();
                } else if (c == '}' && depth > 0) {
                    --depth;
                    advance();
                } else if (depth > 0 && (c == '"' || c == '\'')) {
                    advance();
                    while (!at_end() && peek() != c && peek() != '\n') {
                        if (advance() == '\\' && !at_end() && peek() != '\n') advance();
                    }
                    if (peek() == c) advance();
                } else {
                    advance();
                }
            }

            if (peek() != '"') {
                const char *message = depth > 0 ? "Missing } and closing \" in f-string" : "Missing closing \" in f-string";
                diags_.error("unclosed-quote", message, span(start, where));
                add(TokenKind::Error, start, where);
                return;
            }
            advance();
            add(TokenKind::FString, start, where);
        };

        while (true) {
            skip_whitespace_and_comments();
            if (at_end())
                break;

            const std::size_t start = pos_;
            const SourceLocation where{.file = file_, .line = line_, .column = column_};
            const char c = advance();

            switch (c) {
                case '(': add(TokenKind::LParen, start, where); break;
                case ')': add(TokenKind::RParen, start, where); break;
                case '{': add(TokenKind::LBrace, start, where); break;
                case '}': add(TokenKind::RBrace, start, where); break;
                case '[': add(TokenKind::LBracket, start, where); break;
                case ']': add(TokenKind::RBracket, start, where); break;
                case ',': add(TokenKind::Comma, start, where); break;
                case ';': add(TokenKind::Semicolon, start, where); break;
                case '.':
                    if (peek() == '.' && peek(1) == '.') {
                        advance();
                        advance();
                        add(TokenKind::Ellipsis, start, where);
                    } else if (peek() == '.') {
                        advance();
                        add(match('=') ? TokenKind::DotDotEq : TokenKind::DotDot, start, where);
                    } else {
                        add(TokenKind::Dot, start, where);
                    }
                    break;
                case '@': add(TokenKind::At, start, where); break;
                case '#': add(TokenKind::Hash, start, where); break;
                case '~': add(TokenKind::Tilde, start, where); break;
                case '%': add(match('=') ? TokenKind::PercentEq : TokenKind::Percent, start, where); break;
                case '^': add(match('=') ? TokenKind::CaretEq : TokenKind::Caret, start, where); break;

                // two-character tokens: match() takes the second character only if it's there
                case ':': add(match(':') ? TokenKind::ColonColon : TokenKind::Colon, start, where); break;
                case '+': add(match('=') ? TokenKind::PlusEq : TokenKind::Plus, start, where); break;
                case '-': add(match('=') ? TokenKind::MinusEq : TokenKind::Minus, start, where); break;
                case '*': add(match('=') ? TokenKind::StarEq : TokenKind::Star, start, where); break;
                case '/': add(match('=') ? TokenKind::SlashEq : TokenKind::Slash, start, where); break;
                case '=': add(match('=') ? TokenKind::EqEq : TokenKind::Eq, start, where); break;
                case '!': add(match('=') ? TokenKind::BangEq : TokenKind::Bang, start, where); break;
                case '&': add(match('&') ? TokenKind::AmpAmp : match('=') ? TokenKind::AmpEq : TokenKind::Amp, start, where); break;
                case '|': add(match('|') ? TokenKind::PipePipe : match('=') ? TokenKind::PipeEq : TokenKind::Pipe, start, where); break;
                case '?': add(TokenKind::Question, start, where); break;

                case '<':
                    if (match('='))
                        add(TokenKind::LtEq, start, where);
                    else if (match('<'))
                        add(match('=') ? TokenKind::LtLtEq : TokenKind::LtLt, start, where);
                    else
                        add(TokenKind::Lt, start, where);
                    break;
                case '>':
                    if (match('='))
                        add(TokenKind::GtEq, start, where);
                    else if (match('>'))
                        add(match('=') ? TokenKind::GtGtEq : TokenKind::GtGt, start, where);
                    else
                        add(TokenKind::Gt, start, where);
                    break;

                case '"':
                case '\'': lex_quoted(c, start, where); break;

                default:
                    if (is_decimal_digit(c)) {
                        lex_number(c, start, where);
                    } else if (c == 'f' && peek() == '"') {
                        advance();
                        lex_format_string(start, where);
                    } else if (is_identifier_start(c)) {
                        while (is_identifier_char(peek()))
                            advance();
                        const auto word = source_.substr(start, pos_ - start);
                        const auto keyword = keywords.find(word);
                        add(keyword != keywords.end() ? keyword->second : TokenKind::Identifier, start, where);
                    } else {
                        // é is two bytes: take the whole character, so it's one error that shows it
                        const std::size_t length = utf8_sequence_length(static_cast<unsigned char>(c));
                        for (std::size_t i = 1; i < length && !at_end(); ++i) advance();

                        const auto character = source_.substr(start, pos_ - start);
                        diags_.error("unexpected-character", std::format("Unexpected character '{}'", character),
                                     span(start, where));
                        add(TokenKind::Error, start, where);
                    }
                    break;
            }
        }

        tokens.push_back(Token{
            .kind = TokenKind::EndOfFile,
            .text = {},
            .location = {.file = file_, .line = line_, .column = column_},
            .newline_before = newline_before,
        });
        return tokens;
    }
} // namespace eliz
