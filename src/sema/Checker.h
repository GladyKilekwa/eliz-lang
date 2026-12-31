#pragma once

#include "ast/Ast.h"
#include "sema/Scope.h"
#include "sema/Type.h"
#include "support/Diagnostic.h"
#include <deque>
#include <optional>
#include <span>
#include <unordered_map>
#include <unordered_set>

namespace eliz::sema {
    // One file to check, with what its imports found.
    struct SourceUnit {
        const ast::File *ast = nullptr;
        std::vector<const ast::File *> imports; // one for each ast->imports; null where it couldn't be loaded
        bool is_prelude = false;                // its pub names are visible in every file, with no import
    };

    // Checks that parsed files make sense: names, written types, and the type of every
    // expression, statement and function. All the files of a program are checked together, so a
    // type is the same object in every file that uses it.
    class Checker {
    public:
        explicit Checker(Diagnostics &diags) : diags_(diags) {}

        void check(std::span<const SourceUnit> units);

    private:
        struct FileState;

        // The files a name before :: stands for: io in io::println. Several files can say
        // `module std`; importing them all puts their pub names together under std::.
        struct ImportedModule {
            std::vector<const FileState *> files;
            bool failed = false; // one of the files couldn't be loaded, which was already reported
        };

        struct FileState {
            const SourceUnit *unit;
            Scope scope; // its top-level names; inside the prelude's, unless it's off
            std::unordered_map<std::string_view, ImportedModule> imports;
            bool has_failed_import = false; // then an unknown module name is most likely that one
        };

        // While it exists, the checker works at another file's top level, such as to resolve an
        // alias declared there. The previous file comes back when it goes.
        class InFile {
        public:
            InFile(Checker &checker, FileState &file);
            ~InFile();
            InFile(const InFile &) = delete;
            InFile &operator=(const InFile &) = delete;

        private:
            Checker &checker_;
            FileState *outer_file_;
            Scope *outer_scope_;
        };

        // ---- files and modules ----
        FileState &add_file(const SourceUnit &unit, const Scope *parent);
        bool uses_prelude(const SourceUnit &unit) const;
        void bind_imports(FileState &file);
        void warn_about_naming(const ast::File &file);
        FileState &owner_of(const ast::Decl &decl);
        bool is_in_this_file(const ast::Decl &decl);

        // io::println: a pub name from a module this file imports. is_module is false when the
        // name before :: isn't an imported module at all.
        struct ModuleMember {
            bool is_module = false;
            const Symbol *symbol = nullptr; // null, with an error already reported, when it's not usable
        };
        ModuleMember find_in_module(std::string_view module, std::string_view member, SourceLocation at);
        void report_unknown_module(std::string_view module, SourceLocation at);
        std::string where_declared(const ast::Decl &decl);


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
        const Type *alias_value(const ast::AliasDecl &alias); // alias print = io::println
        const Type *global_type(const ast::VarDecl &global);

        // ---- written types ----
        const Type *resolve_type(const ast::TypeExpr &type);
        const Type *resolve_named_type(const ast::NamedType &named);
        const Type *type_named_by(const Symbol &symbol, const ast::NamedType &named);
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
        const Type *check_qualified_name(const ast::NameExpr &name); // io::println, Point::origin, geometry::Vec2::new
        const Type *value_of(const Symbol &symbol, const ast::NameExpr &name, bool outside_lambda);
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
        // Point::origin: function is the name after the type's
        const Type *check_type_path(const ast::NameExpr &name, const Symbol &owner, std::string_view function);
        void check_can_build(const StructType &type, SourceLocation at);
        void check_method_is_visible(const ast::FunctionDecl &method, SourceLocation at);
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

        Scope prelude_scope_;           // the prelude's pub names, around every file that uses it
        std::deque<FileState> files_;   // a deque, so a FileState never moves: scopes point at each other
        std::unordered_map<const ast::File *, FileState *> file_states_;
        std::unordered_map<const ast::Decl *, FileState *> owners_; // the file each top-level declaration and method is in
        FileState *file_ = nullptr;     // the file being checked
        Scope *scope_ = nullptr;        // the innermost scope at the point being checked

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
