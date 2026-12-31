#pragma once

#include "ast/Ast.h"
#include "sema/Scope.h"
#include "sema/Type.h"
#include "support/Diagnostic.h"
#include <optional>
#include <unordered_map>
#include <unordered_set>

namespace eliz::sema {
    // Checks that a parsed file makes sense: names, written types, and the type of every
    // expression, statement and function.
    class Checker {
    public:
        explicit Checker(Diagnostics &diags) : diags_(diags) {}

        void check(const ast::File &file);

    private:
        // ---- names ----
        bool declare(Scope &scope, Symbol symbol); // false, with an error, if the name is taken there
        void declare_local(Symbol symbol);          // into scope_, warning when it hides a local
        void declare_top_level(const ast::File &file);
        void declare_generic_params(Scope &scope, const std::vector<ast::GenericParam> &params);

        // ---- types of declarations ----
        void resolve_struct_fields(const ast::StructDecl &decl);
        void check_contains_itself(const ast::StructDecl &decl);
        void resolve_signature(const ast::FunctionDecl &function, const Type *self_type);
        const Type *alias_type(const ast::AliasDecl &alias);
        const Type *global_type(const ast::VarDecl &global);

        // ---- written types ----
        const Type *resolve_type(const ast::TypeExpr &type);
        const Type *resolve_named_type(const ast::NamedType &named);
        bool report_bad_integer_width(const ast::NamedType &named); // true if it was one
        void report_unknown_type(const ast::NamedType &named);
        void report_not_a_type(const ast::NamedType &named, const Symbol &symbol);

        // ---- functions and statements ----
        void check_function(const ast::FunctionDecl &function);
        void check_body(const ast::Stmt &body, const Type *result, const ast::TypeExpr *written_result);
        void check_statement(const ast::Stmt &stmt);
        void check_block(const ast::BlockStmt &block);
        void check_variable(const ast::Variable &variable);
        void check_assign(const ast::AssignStmt &assign);
        void check_condition(const ast::Ptr<ast::Expr> &condition);
        void check_return(const ast::ReturnStmt &stmt);
        bool always_returns(const ast::Stmt &stmt) const;

        // ---- expressions: each returns the expression's type; expected, if given, is the type
        // the context wants, which literals, lists, null and lambdas take on ----
        const Type *check_expression(const ast::Expr &expr, const Type *expected = nullptr);
        const Type *check_child(const ast::Ptr<ast::Expr> &expr, const Type *expected = nullptr);
        const Type *check_by_kind(const ast::Expr &expr, const Type *expected);
        // minus is the - in front of it, or null
        const Type *check_integer_literal(const ast::IntegerExpr &literal, const Type *expected, const ast::UnaryExpr *minus);
        const Type *check_char_literal(const ast::CharExpr &literal, const Type *expected);
        const Type *check_null(const ast::NullExpr &null, const Type *expected);
        const Type *check_name(const ast::NameExpr &name);
        const Type *check_unary(const ast::UnaryExpr &unary, const Type *expected);
        const Type *check_binary(const ast::BinaryExpr &binary, const Type *expected);
        const Type *check_call(const ast::CallExpr &call);
        const Type *check_member(const ast::MemberExpr &member);
        const Type *check_index(const ast::IndexExpr &index);
        const Type *check_if_expression(const ast::IfExpr &if_expr, const Type *expected);
        const Type *check_tuple(const ast::TupleExpr &tuple, const Type *expected);
        const Type *check_construct(const ast::ConstructExpr &construct);
        const Type *check_init_list(const ast::InitListExpr &list, const Type *expected);
        const Type *check_lambda(const ast::LambdaExpr &lambda, const Type *expected);

        // ---- members: fields, .len, methods, and functions named through a type ----
        void register_method(const Type *owner, const ast::FunctionDecl &function);
        const ast::FunctionDecl *find_method(const Type *owner, std::string_view name) const;
        const Type *member_type(const ast::MemberExpr &member, const Type *object);
        const Type *check_method_call(const ast::CallExpr &call, const ast::MemberExpr &member, const Type *object,
                                      const ast::FunctionDecl &method);
        void check_self_can_change(const ast::MemberExpr &member, const ast::FunctionDecl &method);
        const Type *check_type_path(const ast::NameExpr &name, const Symbol &owner); // Point::origin
        void report_unknown_member(const ast::MemberExpr &member, const Type *owner);

        // The arguments of a call against the function's parameters, from the first one given.
        // A method skips its self, which is the value before the dot.
        void check_arguments(const ast::CallExpr &call, const FunctionType &function, std::size_t first_param,
                             std::optional<SourceLocation> declared_at);

        // ---- comparing types ----
        // That a value of type found can go where wanted is needed. Numbers convert, with a
        // warning; anything else that differs is an error. wanted_from points at what asked for it.
        void require(const ast::Expr &expr, const Type *found, const Type *wanted,
                     std::optional<SourceLocation> wanted_from = std::nullopt);
        void warn_implicit_conversion(const ast::Expr &expr, const Type *from, const Type *to);
        void warn_c_string_conversion(const ast::Expr &expr);
        void report_str_to_c_string(const ast::Expr &expr, std::optional<SourceLocation> wanted_from);
        bool is_assignable(const ast::Expr &target, const Symbol **constant) const;
        const Type *type_of(const ast::Expr &expr) const; // as already checked; the error type if it wasn't

        Diagnostics &diags_;
        TypeContext types_;
        Scope *file_scope_ = nullptr;
        Scope *scope_ = nullptr; // the innermost scope at the point being checked

        // the type each declaration stands for; structs are kept apart because their fields are
        // filled in after they're made
        std::unordered_map<const ast::StructDecl *, StructType *> struct_types_;
        std::unordered_map<const ast::Decl *, const Type *> decl_types_; // aliases, functions, globals
        std::unordered_set<const ast::AliasDecl *> aliases_being_resolved_; // to catch alias A = @B, alias B = @A
        std::unordered_set<const ast::VarDecl *> globals_being_resolved_;

        // the functions in each type's extend blocks, in the order written
        std::unordered_map<const Type *, std::vector<const ast::FunctionDecl *>> methods_;

        std::unordered_map<const ast::Expr *, const Type *> expression_types_; // for code generation

        // the function or lambda whose body is being checked
        struct Body {
            const Type *result = nullptr; // null while it's still being worked out from `= expr`
            const ast::TypeExpr *written_result = nullptr;
            int loop_depth = 0;
        };
        Body body_;
    };
} // namespace eliz::sema
