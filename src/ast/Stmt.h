#pragma once

#include "ast/Expr.h"
#include "ast/Node.h"
#include "ast/Type.h"
#include "lexer/Token.h"
#include "support/Diagnostic.h"
#include <optional>
#include <string_view>
#include <vector>

namespace eliz::ast {
    struct Stmt {
        enum class Kind { Block, Expr, Var, Unpack, Assign, If, While, For, Return, Fail, Break, Continue, Defer };

        const Kind kind;
        SourceLocation location;

        virtual ~Stmt() = default;

    protected:
        Stmt(Kind kind, SourceLocation location) : kind(kind), location(location) {}
    };

    // Shared by local variables (VarStmt) and globals (VarDecl).
    struct Variable {
        std::string_view name;
        SourceLocation name_location;
        Ptr<TypeExpr> type; // null when inferred: var b = 7
        Ptr<Expr> value;   // null when not given
        bool is_const = false;
    };

    struct BlockStmt : Stmt {
        static constexpr auto Kind = Stmt::Kind::Block;
        std::vector<Ptr<Stmt>> statements;

        explicit BlockStmt(SourceLocation at) : Stmt(Kind, at) {}
    };

    struct ExprStmt : Stmt { // a call on its own line
        static constexpr auto Kind = Stmt::Kind::Expr;
        Ptr<Expr> expr;

        explicit ExprStmt(SourceLocation at) : Stmt(Kind, at) {}
    };

    struct VarStmt : Stmt {
        static constexpr auto Kind = Stmt::Kind::Var;
        Variable variable;

        explicit VarStmt(SourceLocation at) : Stmt(Kind, at) {}
    };

    // var (q, r) = divide(7, 2): each name gets one part of the tuple; `_` skips a part
    struct UnpackStmt : Stmt {
        static constexpr auto Kind = Stmt::Kind::Unpack;
        std::vector<Variable> variables; // only names, in order
        Ptr<Expr> value;

        explicit UnpackStmt(SourceLocation at) : Stmt(Kind, at) {}
    };

    // `_` in var (q, _) = ...: the part is dropped, not kept
    inline bool is_skipped(const Variable &variable) { return variable.name == "_"; }

    struct AssignStmt : Stmt { // a = b  a += b
        static constexpr auto Kind = Stmt::Kind::Assign;
        TokenKind op;
        Ptr<Expr> target;
        Ptr<Expr> value;

        explicit AssignStmt(SourceLocation at) : Stmt(Kind, at) {}
    };

    struct IfStmt : Stmt {
        static constexpr auto Kind = Stmt::Kind::If;
        Ptr<Expr> condition;
        Ptr<BlockStmt> then_branch;
        Ptr<Stmt> else_branch; // null, a BlockStmt, or another IfStmt for else if

        explicit IfStmt(SourceLocation at) : Stmt(Kind, at) {}
    };

    struct WhileStmt : Stmt {
        static constexpr auto Kind = Stmt::Kind::While;
        Ptr<Expr> condition;
        Ptr<BlockStmt> body;

        explicit WhileStmt(SourceLocation at) : Stmt(Kind, at) {}
    };

    // A name a for loop gives each value: the i and x in `for i, &x in list`
    struct LoopName {
        std::string_view name;
        SourceLocation location;
    };

    // for i in 0..10 by 2 { }    for x in list { }    for i, &x in list { }
    struct ForStmt : Stmt {
        static constexpr auto Kind = Stmt::Kind::For;
        std::optional<LoopName> index; // the i in `for i, x in list`
        LoopName value;                // the i of a range, or the x of a list
        std::vector<LoopName> parts;   // for (name, age) in people: the tuple's parts, and value has no name
        bool by_reference = false;     // for &x in list: x is the element itself, and can be changed
        Ptr<Expr> iterable;            // the list, or the start of a range
        Ptr<Expr> range_end;           // null when looping over a list
        bool inclusive = false;        // 0..=10
        Ptr<Expr> step;                // by 2; null for 1
        Ptr<BlockStmt> body;

        bool is_range() const { return range_end != nullptr; }

        explicit ForStmt(SourceLocation at) : Stmt(Kind, at) {}
    };

    struct ReturnStmt : Stmt {
        static constexpr auto Kind = Stmt::Kind::Return;
        Ptr<Expr> value; // null for a bare return

        explicit ReturnStmt(SourceLocation at) : Stmt(Kind, at) {}
    };

    struct FailStmt : Stmt { // fail @ParseError { at: 3 }: returns the error
        static constexpr auto Kind = Stmt::Kind::Fail;
        Ptr<Expr> error;

        explicit FailStmt(SourceLocation at) : Stmt(Kind, at) {}
    };

    struct BreakStmt : Stmt {
        static constexpr auto Kind = Stmt::Kind::Break;

        explicit BreakStmt(SourceLocation at) : Stmt(Kind, at) {}
    };

    struct ContinueStmt : Stmt {
        static constexpr auto Kind = Stmt::Kind::Continue;

        explicit ContinueStmt(SourceLocation at) : Stmt(Kind, at) {}
    };

    struct DeferStmt : Stmt {
        static constexpr auto Kind = Stmt::Kind::Defer;
        Ptr<Stmt> body;

        explicit DeferStmt(SourceLocation at) : Stmt(Kind, at) {}
    };

    // One thing a case matches: North, 3, "build", or a range 'a'..='z'
    struct CasePattern {
        Ptr<Expr> value;
        Ptr<Expr> range_end; // null unless it's a range
        bool inclusive = false;
    };

    // case North, South { ... }    case 3 = "three"    else { ... }
    struct SwitchCase {
        SourceLocation location;           // the case or else
        std::vector<CasePattern> patterns; // empty for else
        Ptr<Expr> value;                   // case X = value
        Ptr<BlockStmt> body;               // case X { }
        std::string_view name;             // case Circle as c: what was matched, by a name of its own
        SourceLocation name_location;
        SourceLocation as_location;

        bool is_else() const { return patterns.empty(); }
    };

    // A switch on its own line runs one case. Used as a value, as in var name = switch d { ... },
    // each case gives the value with =. Kept with the statements because its cases hold blocks.
    struct SwitchExpr : Expr {
        static constexpr auto Kind = Expr::Kind::Switch;
        Ptr<Expr> subject;
        std::vector<SwitchCase> cases;
        bool is_statement = false; // on its own line, so no value is wanted from it
        SourceLocation closing_brace;

        explicit SwitchExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    // found else -1, or found else { return }: the value, or if it's null the fallback. The block
    // has to leave, with return, break or continue.
    struct ElseExpr : Expr {
        static constexpr auto Kind = Expr::Kind::Else;
        Ptr<Expr> value;
        Ptr<Expr> fallback;   // else -1
        Ptr<BlockStmt> block; // else { return }
        std::string_view name; // else as e { ... }: the error, or null, that was caught
        SourceLocation name_location;

        explicit ElseExpr(SourceLocation at) : Expr(Kind, at) {}
    };
} // namespace eliz::ast
