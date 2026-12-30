#pragma once

#include "ast/Expr.h"
#include "ast/Node.h"
#include "ast/Type.h"
#include "lexer/Token.h"
#include "support/Diagnostic.h"
#include <string_view>
#include <vector>

namespace eliz::ast {
    struct Stmt {
        enum class Kind { Block, Expr, Var, Assign, If, While, Return, Break, Continue, Defer };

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

    struct ReturnStmt : Stmt {
        static constexpr auto Kind = Stmt::Kind::Return;
        Ptr<Expr> value; // null for a bare return

        explicit ReturnStmt(SourceLocation at) : Stmt(Kind, at) {}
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
} // namespace eliz::ast
