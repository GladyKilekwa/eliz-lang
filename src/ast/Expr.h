#pragma once

#include "ast/Node.h"
#include "ast/Type.h"
#include "lexer/Token.h"
#include "support/Diagnostic.h"
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace eliz::ast {
    struct Expr {
        enum class Kind {
            Integer, Float, String, Char, Bool, Null,
            Name, Unary, Binary, Call, Member, Index, Slice,
            If, Switch, Is, Else, Try, Tuple, Construct, InitList, Sizeof, Lambda, Format,
        };

        const Kind kind;
        SourceLocation location; // what errors point at: the operator in a + b, the ( of a call
        SourceLocation span;     // the whole expression; length 0 when it runs over several lines

        virtual ~Expr() = default;

    protected:
        Expr(Kind kind, SourceLocation location) : kind(kind), location(location) {}
    };

    // ---- Literals (text is the token's text; the checker works out the value) ----
    struct IntegerExpr : Expr {
        static constexpr auto Kind = Expr::Kind::Integer;
        std::string_view text;

        explicit IntegerExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    struct FloatExpr : Expr {
        static constexpr auto Kind = Expr::Kind::Float;
        std::string_view text;

        explicit FloatExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    struct StringExpr : Expr {
        static constexpr auto Kind = Expr::Kind::String;
        std::string_view text;

        explicit StringExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    // f"sum is {a + b:.2}!": text and values, in order
    struct FormatExpr : Expr {
        struct Part {
            std::string text;                    // with escapes and {{ }} already turned into what they mean
            Ptr<Expr> value;                     // null for a text part
            std::optional<std::uint32_t> decimals; // {x:.2}
            std::optional<std::uint32_t> width;    // {x:8}: at least 8 characters
            char align = 0;                        // {x:<8} '<', {x:>8} '>', {x:^8} '^'; 0 for the type's own way
            bool zeros = false;                    // {x:08}: a number padded with 0s
            SourceLocation format_location;      // the :.2, for errors
        };

        static constexpr auto Kind = Expr::Kind::Format;
        std::vector<Part> parts;

        explicit FormatExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    struct CharExpr : Expr {
        static constexpr auto Kind = Expr::Kind::Char;
        std::string_view text;

        explicit CharExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    struct BoolExpr : Expr {
        static constexpr auto Kind = Expr::Kind::Bool;
        bool value = false;

        explicit BoolExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    struct NullExpr : Expr {
        static constexpr auto Kind = Expr::Kind::Null;

        explicit NullExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    // ---- Names and operators ----------------------------------------------------
    struct NameExpr : Expr { // x, Point::origin, max!<i32>
        static constexpr auto Kind = Expr::Kind::Name;
        std::vector<std::string_view> path;
        std::vector<Ptr<TypeExpr>> generic_args;
        Ptr<TypeExpr> owner; // List<Token> in @List<Token>::new, with the type written out in full

        explicit NameExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    struct UnaryExpr : Expr { // -x  !x  ~x  *p  &x
        static constexpr auto Kind = Expr::Kind::Unary;
        TokenKind op;
        Ptr<Expr> operand;

        explicit UnaryExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    struct BinaryExpr : Expr {
        static constexpr auto Kind = Expr::Kind::Binary;
        TokenKind op;
        Ptr<Expr> lhs;
        Ptr<Expr> rhs;

        explicit BinaryExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    struct CallExpr : Expr {
        static constexpr auto Kind = Expr::Kind::Call;
        Ptr<Expr> callee;
        std::vector<Ptr<Expr>> args;

        explicit CallExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    struct MemberExpr : Expr { // p.x, or pair.0
        static constexpr auto Kind = Expr::Kind::Member;
        Ptr<Expr> object;
        std::string_view member;
        SourceLocation member_location;

        explicit MemberExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    // The 1 in pair.1; nullopt when the member is a name
    inline std::optional<std::uint64_t> tuple_position(const MemberExpr &member) {
        if (member.member.empty() || member.member[0] < '0' || member.member[0] > '9') return std::nullopt;
        return integer_value(member.member);
    }

    struct IndexExpr : Expr { // a[i]
        static constexpr auto Kind = Expr::Kind::Index;
        Ptr<Expr> object;
        Ptr<Expr> index;

        explicit IndexExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    struct SliceExpr : Expr { // a[1..3]  text[2..]  a[..n]  a[1..=3]
        static constexpr auto Kind = Expr::Kind::Slice;
        Ptr<Expr> object;
        Ptr<Expr> from; // null from the start
        Ptr<Expr> to;   // null to the end
        bool inclusive = false;

        explicit SliceExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    struct IfExpr : Expr { // if c { a } else { b }
        static constexpr auto Kind = Expr::Kind::If;
        Ptr<Expr> condition;
        Ptr<Expr> then_value;
        Ptr<Expr> else_value; // another IfExpr for else if

        explicit IfExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    struct TupleExpr : Expr { // (a / b, a % b)
        static constexpr auto Kind = Expr::Kind::Tuple;
        std::vector<Ptr<Expr>> elements;

        explicit TupleExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    // ---- Typed values ---------------------------------------------------------------
    struct ConstructExpr : Expr { // @i64(0)  @Point(5, 6)
        static constexpr auto Kind = Expr::Kind::Construct;
        Ptr<TypeExpr> type;
        std::vector<Ptr<Expr>> args;

        explicit ConstructExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    struct InitListExpr : Expr { // {1, 2}  @Point { x: 3, y: 4 }
        struct Element {
            std::string_view field; // empty when not named
            Ptr<Expr> value;
        };

        static constexpr auto Kind = Expr::Kind::InitList;
        Ptr<TypeExpr> type; // null when written without one
        std::vector<Element> elements;

        explicit InitListExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    struct SizeofExpr : Expr {
        static constexpr auto Kind = Expr::Kind::Sizeof;
        Ptr<TypeExpr> type;

        explicit SizeofExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    // @typeof(x): the type of an expression, which is only checked, never run. Kept here, with
    // the expressions it holds, rather than with the other types.
    struct TypeofType : TypeExpr {
        static constexpr auto Kind = TypeExpr::Kind::Typeof;
        Ptr<Expr> expr;

        explicit TypeofType(SourceLocation at) : TypeExpr(Kind, at) {}
    };

    // s is Circle: whether a union holds that part (or one of those parts)
    struct TryExpr : Expr { // try parse(text): what it gives, or its error passed up to the caller
        static constexpr auto Kind = Expr::Kind::Try;
        Ptr<Expr> value;

        explicit TryExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    struct IsExpr : Expr {
        static constexpr auto Kind = Expr::Kind::Is;
        Ptr<Expr> value;
        Ptr<TypeExpr> type;

        explicit IsExpr(SourceLocation at) : Expr(Kind, at) {}
    };
} // namespace eliz::ast
