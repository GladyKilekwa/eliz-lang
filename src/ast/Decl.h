#pragma once

#include "ast/Expr.h"
#include "ast/Node.h"
#include "ast/Stmt.h"
#include "ast/Type.h"
#include "support/Diagnostic.h"
#include <string_view>
#include <vector>

namespace eliz::ast {
    struct Attribute { // #(entry)  #(deprecated: "use add2")
        std::string_view name;
        Ptr<Expr> value; // null for a bare name, which means true
        Ptr<TypeExpr> type;
        SourceLocation location;
    };

    struct GenericParam { // T, or T: Shape
        std::string_view name;
        std::vector<Ptr<TypeExpr>> constraints;
        SourceLocation location;
    };

    struct Decl {
        enum class Kind { Function, Struct, Enum, Interface, Extend, Alias, Var };

        const Kind kind;
        SourceLocation location;
        std::string_view name; // empty for extend
        SourceLocation name_location;
        bool is_pub = false;
        std::vector<Attribute> attributes;

        virtual ~Decl() = default;

    protected:
        Decl(Kind kind, SourceLocation location) : kind(kind), location(location) {}
    };

    struct Param {
        std::string_view name;
        Ptr<TypeExpr> type;        // null for self, and for a lambda's parameter written without one
        bool is_self = false;
        bool by_reference = false; // &self
        bool is_variadic = false;  // nums ...@i32, which is a @[]i32 inside the function
        SourceLocation location;   // from the & of &self
        SourceLocation name_location;
    };

    // funct(a @i32, b @i32) @bool = a < b, used as a value. It can't capture local variables.
    // Defined here rather than in Expr.h because it needs Param and Stmt.
    struct LambdaExpr : Expr {
        static constexpr auto Kind = Expr::Kind::Lambda;
        std::vector<Param> params;
        Ptr<TypeExpr> return_type;    // null when left out: taken from the context or the `= expr`
        Ptr<Stmt> body;               // `= expr` becomes a block with a return, as for functions
        bool has_expression_body = false;
        struct Shared {               // with &total: changed through the lambda, not copied into it
            std::string_view name;
            SourceLocation location;
        };
        std::vector<Shared> shared;

        explicit LambdaExpr(SourceLocation at) : Expr(Kind, at) {}
    };

    struct FunctionDecl : Decl {
        static constexpr auto Kind = Decl::Kind::Function;
        std::vector<GenericParam> generic_params;
        std::vector<Param> params;
        bool is_c_variadic = false; // a bare ... at the end; only without a body
        Ptr<TypeExpr> return_type;  // null means void
        Ptr<Stmt> body;             // null when declared with ';'; `= expr` becomes a block with a return
        bool has_expression_body = false; // = expr: without a return type, it returns what expr gives

        explicit FunctionDecl(SourceLocation at) : Decl(Kind, at) {}
    };

    struct StructDecl : Decl {
        struct Field {
            std::string_view name;
            Ptr<TypeExpr> type;
            Ptr<Expr> default_value; // level @i32 = 1, for when it's left out
            bool is_pub = false;
            bool is_const = false;   // given when the struct is made, and never changed after
            SourceLocation location;
        };

        static constexpr auto Kind = Decl::Kind::Struct;
        std::vector<GenericParam> generic_params;
        std::vector<Field> fields;
        bool is_opaque = false; // struct Handle;

        explicit StructDecl(SourceLocation at) : Decl(Kind, at) {}
    };

    // enum Direction { North, East, South, West }    enum Code @u8 { Ok = 0, Missing = 4 }
    struct EnumDecl : Decl {
        struct Member {
            std::string_view name;
            SourceLocation location;
            Ptr<Expr> value; // = 4; null to count on from the one before
        };

        static constexpr auto Kind = Decl::Kind::Enum;
        Ptr<TypeExpr> backing; // the integer each member is stored as; null for i32
        std::vector<Member> members;

        explicit EnumDecl(SourceLocation at) : Decl(Kind, at) {}
    };

    struct InterfaceDecl : Decl {
        static constexpr auto Kind = Decl::Kind::Interface;
        std::vector<GenericParam> generic_params;
        std::vector<Ptr<FunctionDecl>> functions; // without bodies

        explicit InterfaceDecl(SourceLocation at) : Decl(Kind, at) {}
    };

    struct ExtendDecl : Decl { // extend Circle: Shape { ... }
        static constexpr auto Kind = Decl::Kind::Extend;
        Ptr<TypeExpr> type;
        std::vector<GenericParam> generic_params; // A and B in extend Pair<A, B>
        Ptr<TypeExpr> interface; // null for plain methods
        std::vector<Ptr<FunctionDecl>> functions;

        explicit ExtendDecl(SourceLocation at) : Decl(Kind, at) {}
    };

    struct AliasDecl : Decl { // exactly one of type and target is set
        static constexpr auto Kind = Decl::Kind::Alias;
        Ptr<TypeExpr> type;   // alias int = @i32
        Ptr<NameExpr> target; // alias io = IO, alias add2 = Math::add

        explicit AliasDecl(SourceLocation at) : Decl(Kind, at) {}
    };

    struct VarDecl : Decl { // global or a top-level const
        static constexpr auto Kind = Decl::Kind::Var;
        Variable variable;

        explicit VarDecl(SourceLocation at) : Decl(Kind, at) {}
    };
} // namespace eliz::ast
