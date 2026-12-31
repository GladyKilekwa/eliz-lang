#include "lexer/Highlight.h"
#include "lexer/Lexer.h"
#include "support/Console.h"

namespace eliz {
    namespace {
        Colour colour_of(TokenKind kind) {
            switch (kind) {
                case TokenKind::Module:
                case TokenKind::Import:
                case TokenKind::Alias:
                case TokenKind::Struct:
                case TokenKind::Extend:
                case TokenKind::Interface:
                case TokenKind::Pub:
                case TokenKind::As:
                case TokenKind::Global:
                case TokenKind::Enum:
                case TokenKind::Var:
                case TokenKind::Const:
                case TokenKind::Funct: return Colour::Blue;

                case TokenKind::Return:
                case TokenKind::If:
                case TokenKind::Else:
                case TokenKind::While:
                case TokenKind::For:
                case TokenKind::Switch:
                case TokenKind::Case:
                case TokenKind::Is:
                case TokenKind::Fails:
                case TokenKind::Fail:
                case TokenKind::Try:
                case TokenKind::In:
                case TokenKind::Break:
                case TokenKind::Continue:
                case TokenKind::Defer: return Colour::Magenta;

                case TokenKind::String:
                case TokenKind::FString:
                case TokenKind::Char: return Colour::Green;

                case TokenKind::Integer:
                case TokenKind::Float:
                case TokenKind::True:
                case TokenKind::False:
                case TokenKind::Null:
                case TokenKind::Sizeof: return Colour::Cyan;

                default: return Colour::Default;
            }
        }

        std::string paint(std::string_view text, Colour colour) {
            if (colour == Colour::Default) return std::string(text);
            return console::colourise(text, colour);
        }

        // The text between two tokens: spaces, and maybe a comment running to the end of the line.
        std::string paint_gap(std::string_view gap) {
            const auto comment = gap.find("//");
            if (comment == std::string_view::npos) return std::string(gap);
            return std::string(gap.substr(0, comment)) + paint(gap.substr(comment), Colour::BrightBlack);
        }

        bool is_part_of_type(TokenKind kind) {
            return kind == TokenKind::At || kind == TokenKind::Star || kind == TokenKind::LBracket ||
                   kind == TokenKind::RBracket || kind == TokenKind::Integer || kind == TokenKind::ColonColon ||
                   kind == TokenKind::Identifier;
        }
    } // namespace

    std::string highlight_line(std::string_view line) {
        // A line on its own may not lex cleanly (half a broken string, say). That's fine for
        // colouring, so its errors are thrown away instead of printed.
        Diagnostics ignored;
        Lexer lexer(line, "", ignored);
        const auto tokens = lexer.tokenise();
        ignored.clear();

        std::string out;
        std::size_t copied_up_to = 0;
        bool in_type = false; // from '@' to the end of the type's name, as in @*u8 or @std::Point

        for (std::size_t i = 0; i < tokens.size(); ++i) {
            const Token &token = tokens[i];
            if (token.kind == TokenKind::EndOfFile) break;

            const std::size_t start = token.location.column - 1; // columns are 1-based bytes
            out += paint_gap(line.substr(copied_up_to, start - copied_up_to));

            if (token.kind == TokenKind::At) in_type = true;
            if (in_type && !is_part_of_type(token.kind)) in_type = false;

            if (in_type) {
                out += paint(token.text, Colour::Yellow);
                // the type ends at a name that isn't followed by ::  (EndOfFile is always after us)
                const bool name_ends_here =
                    token.kind == TokenKind::Identifier && tokens[i + 1].kind != TokenKind::ColonColon;
                if (name_ends_here) in_type = false;
            } else {
                out += paint(token.text, colour_of(token.kind));
            }
            copied_up_to = start + token.text.size();
        }
        out += paint_gap(line.substr(copied_up_to));
        return out;
    }
} // namespace eliz
