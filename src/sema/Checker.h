#pragma once

#include "ast/Ast.h"
#include "sema/Scope.h"
#include "sema/Type.h"
#include "support/Diagnostic.h"
#include <deque>
#include <map>
#include <set>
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

    struct Instance;

    // A name from around a lambda that it uses: copied into it when it's made, or with &name,
    // shared with the code around it
    struct Capture {
        std::string_view name;
        const Type *type;
        bool shared = false;
    };

    // A value that owns memory, stored somewhere else: handed over when it's its last use, so
    // the old place no longer drops it, or else copied
    enum class Store { Move, Copy };

    // for x in names, when names is a struct: the all(self) @[]T that gives the values, and its
    // instance for a generic struct such as List
    struct LoopSource {
        const ast::FunctionDecl *method;
        const Instance *instance;
    };

    // One part's method, for a call on a union whose every part has it
    struct PartMethod {
        const ast::FunctionDecl *method;
        const Instance *instance; // for a generic struct
        const FunctionType *type;
    };

    // A struct's own funct to_text(self) @str, for how it looks in an f-string, or funct
    // copy(self), for how it's copied when something holding it is
    struct StructMethod {
        const ast::FunctionDecl *method;
        const Instance *instance; // for a generic struct
    };

    // for i, x in list: x is a value, i its position; in a range, value is the number
    struct LoopTypes {
        const Type *value;
        const Type *position;
    };

    // What checking found in one stretch of code, for code generation. A generic function's
    // body is checked once for each set of types it's used with, and each of those has its own.
    struct Facts {
        std::unordered_map<const ast::Expr *, const Type *> expression_types;
        std::unordered_map<const ast::TypeExpr *, const Type *> written_types;
        std::unordered_map<const ast::Variable *, const Type *> variable_types;
        std::unordered_map<const ast::NameExpr *, const ast::Decl *> declarations;
        std::unordered_map<const ast::CallExpr *, const ast::FunctionDecl *> methods_called;
        std::unordered_map<const ast::NameExpr *, const Instance *> instances_called; // max(3, 9) is max<i32>
        std::unordered_map<const ast::CallExpr *, const Instance *> method_instances; // p.swap() on a Pair<i32, f64>
        std::unordered_map<const ast::ForStmt *, LoopSource> loop_sources; // for x in names, through names.all()
        std::unordered_map<const ast::IndexExpr *, LoopSource> index_sources; // names[2], through names.all() too
        std::unordered_map<const ast::SliceExpr *, LoopSource> slice_sources; // names[1..3], the same
        // s.area() on a Circle | Rect: each part's own area, in the union's order
        std::unordered_map<const ast::CallExpr *, std::vector<PartMethod>> union_calls;
        std::unordered_map<const ast::CallExpr *, std::size_t> interface_calls; // s.area() on a Shape: area's place in Shape
        std::unordered_map<const ast::Expr *, Store> stores; // a variable, field or element stored elsewhere
        // new values that own memory and aren't stored anywhere: dropped after their statement
        std::unordered_set<const ast::Expr *> temporaries;
        std::unordered_set<const ast::CallExpr *> builtin_copies; // s.copy()
        std::unordered_map<const ast::ForStmt *, LoopTypes> loop_types;
        std::unordered_map<const ast::Expr *, std::uint64_t> enum_values; // Direction::North, or North in a case
        // switch name() { ... }: a new value that owns memory, kept until the switch is done
        std::unordered_set<const ast::SwitchExpr *> owned_subjects;
        // case Circle as c: what c is
        std::unordered_map<const ast::SwitchCase *, const Type *> case_names;
        std::unordered_map<const ast::LambdaExpr *, std::vector<Capture>> captures;
        // else as e: what e is
        std::unordered_map<const ast::ElseExpr *, const Type *> else_names;
        std::unordered_map<const ast::ElseExpr *, const Type *> caught;
        // a name read where it's narrowed: s in if s is Circle { s.radius } is the Circle inside s
        std::unordered_map<const ast::NameExpr *, const Type *> narrowed_reads;
        std::unordered_map<const ast::MemberExpr *, const Type *> narrowed_fields; // p.name in if p.name != null { ... }
    };

    // A generic function made for one set of types: max<i32>
    struct Instance {
        const ast::FunctionDecl *decl;
        std::vector<const Type *> type_args;
        const FunctionType *type; // with the types put in
        Facts facts;
    };

    // Checks that parsed files make sense: names, written types, and the type of every
    // expression, statement and function. All the files of a program are checked together, so a
    // type is the same object in every file that uses it.
    class Checker {
    public:
        explicit Checker(Diagnostics &diags) : diags_(diags) {}

        void check(std::span<const SourceUnit> units);

        // ---- what checking found, for code generation; valid while the checker exists ----
        // `in` is the generic instance the code belongs to, or null for ordinary code.
        const Type *type_of(const ast::Expr &expr, const Instance *in = nullptr) const; // the error type if it wasn't checked
        const Type *type_of(const ast::Decl &decl) const; // a function's, global's or alias's
        const Type *written_type(const ast::TypeExpr &type, const Instance *in = nullptr) const;
        const Type *variable_type(const ast::Variable &variable, const Instance *in = nullptr) const;
        LoopTypes loop_types(const ast::ForStmt &loop, const Instance *in = nullptr) const;
        std::optional<LoopSource> loop_source(const ast::ForStmt &loop, const Instance *in = nullptr) const;
        std::optional<LoopSource> index_source(const ast::IndexExpr &index, const Instance *in = nullptr) const;
        std::optional<LoopSource> slice_source(const ast::SliceExpr &slice, const Instance *in = nullptr) const;
        static std::string_view element_field(const ast::InitListExpr &list, std::size_t i, const StructType &type);
        std::optional<StructMethod> text_method(const Type *type) const;
        std::optional<StructMethod> copy_method(const Type *type) const;
        // a Square kept as a Shape: Square's function for each of Shape's that takes self, in order
        const std::vector<StructMethod> &interface_table(const Type *type, const InterfaceType &interface) const;
        bool has_interface_table(const Type *type, const InterfaceType &interface) const {
            return interface_tables_.contains({type, &interface.decl});
        }
        std::optional<std::size_t> interface_call(const ast::CallExpr &call, const Instance *in = nullptr) const;
        static std::vector<const ast::FunctionDecl *> interface_methods(const ast::InterfaceDecl &interface);
        const std::vector<PartMethod> *union_call(const ast::CallExpr &call, const Instance *in = nullptr) const;
        std::optional<std::uint64_t> enum_value(const ast::Expr &expr, const Instance *in = nullptr) const;
        bool owns_subject(const ast::SwitchExpr &switch_expr, const Instance *in = nullptr) const;
        const Type *case_name_type(const ast::SwitchCase &arm, const Instance *in = nullptr) const; // null without one
        const Type *else_name_type(const ast::ElseExpr &else_expr, const Instance *in = nullptr) const;
        std::vector<Capture> captures(const ast::LambdaExpr &lambda, const Instance *in = nullptr) const;
        const Type *caught_by(const ast::ElseExpr &else_expr, const Instance *in = nullptr) const; // the null and errors it takes
        const Type *narrowed_type(const ast::NameExpr &name, const Instance *in = nullptr) const; // null if it isn't
        const Type *narrowed_field(const ast::MemberExpr &member, const Instance *in = nullptr) const;
        const StructType *struct_type(const ast::StructDecl &decl) const;
        // the top-level declaration or method a name stands for, with aliases followed; null for
        // locals and parameters
        const ast::Decl *declaration_of(const ast::NameExpr &name, const Instance *in = nullptr) const;
        const ast::FunctionDecl *method_called(const ast::CallExpr &call, const Instance *in = nullptr) const; // p.move(1, 2)
        const Instance *instance_called(const ast::NameExpr &name, const Instance *in = nullptr) const; // max in max(3, 9)
        const std::deque<Instance> &instances() const { return instances_; }
        std::optional<Store> store_of(const ast::Expr &expr, const Instance *in = nullptr) const;
        bool is_temporary(const ast::Expr &expr, const Instance *in = nullptr) const;
        bool is_builtin_copy(const ast::CallExpr &call, const Instance *in = nullptr) const;

        // Whether a value of the type owns memory, which is freed when the value is dropped at the
        // end of its block: a str, or a struct, array or tuple holding one, or with its own drop
        bool needs_drop(const Type *type) const;
        const ast::FunctionDecl *drop_method(const Type *type) const; // funct drop(&self), if it has one
        // a generic struct's drop, made for this one: List<i32>.drop
        const Instance *drop_instance(const Type *type) const;
        const Instance *method_instance(const ast::CallExpr &call, const Instance *in = nullptr) const;
        // for a method in extend Pair<A, B>, A and B, then the function's own <...>
        std::vector<const ast::GenericParam *> all_generic_params(const ast::FunctionDecl &function) const;
        bool is_generic(const ast::FunctionDecl &function) const;
        const ast::StructDecl *owner_struct(const ast::FunctionDecl &method) const; // Pair for a method of extend Pair<A, B>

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
        // T and U in funct<T, U>. Given types, each name stands for one of them, for checking a
        // body; without, they stand for themselves, for a signature.
        void declare_generic_params(Scope &scope, const std::vector<ast::GenericParam> &params,
                                    const std::vector<const Type *> *bound_to = nullptr, std::size_t first = 0);
        const ast::InterfaceDecl *interface_named(const ast::TypeExpr &type); // Shape in T: Shape
        void check_implements(const ast::ExtendDecl &extend, const Type *self_type);

        // ---- types of declarations ----
        void resolve_struct_fields(const ast::StructDecl &decl);
        void check_contains_itself(const ast::StructDecl &decl);
        void resolve_signature(const ast::FunctionDecl &function, const Type *self_type);
        const Type *alias_type(const ast::AliasDecl &alias);
        const Type *alias_value(const ast::AliasDecl &alias); // alias print = io::println
        const Type *global_type(const ast::VarDecl &global);

        // ---- written types ----
        const Type *resolve_type(const ast::TypeExpr &type); // remembers it, then resolve_type_by_kind
        const Type *resolve_type_once(const ast::TypeExpr &type);
        const Type *check_slice(const ast::SliceExpr &slice);
        void check_field_defaults(const ast::StructDecl &decl);
        std::vector<Edit> copy_edits(const ast::Expr &expr, SourceLocation at) const;
        std::optional<std::pair<LoopSource, const Type *>> items_of(const ast::Expr &object, const Type *type);
        const Type *check_owned_name(const ast::NameExpr &name);
        const Type *check_type_function(const ast::NameExpr &name, const Type *type, std::string_view function);
        const Type *resolve_type_by_kind(const ast::TypeExpr &type);
        const Type *resolve_named_type(const ast::NamedType &named);
        const Type *type_named_by(const Symbol &symbol, const ast::NamedType &named);
        const Type *struct_instance(const ast::StructDecl &decl, const ast::NamedType &named); // Pair<i32, f64>
        const StructType *instance_of_struct(const ast::StructDecl &decl, const std::vector<const Type *> &args);
        bool report_bad_integer_width(const ast::NamedType &named); // true if it was one
        void report_unknown_type(const ast::NamedType &named);
        void report_not_a_type(const ast::NamedType &named, const Symbol &symbol);

        // ---- functions and statements ----
        void check_function(const ast::FunctionDecl &function);
        // gives back what it returns: as written, or from the `= expr` when the type has none
        const Type *check_function_body(const ast::FunctionDecl &function, const FunctionType &type, Scope &parameters);
        const Type *check_body(const ast::Stmt &body, const Type *result, const ast::TypeExpr *written_result);
        // funct add(a @i32, b @i32) = a + b: what it returns comes from a + b
        static bool infers_result(const ast::FunctionDecl &function);
        // A function's type, worked out first when it comes from its `= expr`: always use this,
        // never decl_types_, for a function
        const FunctionType &function_type(const ast::FunctionDecl &function);
        void infer_result(const ast::FunctionDecl &function);
        void report_calls_itself(const ast::FunctionDecl &function);
        void check_statement(const ast::Stmt &stmt);
        void check_block(const ast::BlockStmt &block);
        void check_if(const ast::IfStmt &if_stmt);
        void check_variable(const ast::Variable &variable);
        void check_assign(const ast::AssignStmt &assign);
        void check_condition(const ast::Ptr<ast::Expr> &condition);
        void check_for(const ast::ForStmt &loop);
        void check_unpack(const ast::UnpackStmt &unpack);
        void explain_constant(Diagnostic &error, const Symbol &constant) const; // why it can't change
        const Type *check_range(const ast::ForStmt &loop);
        const Type *check_list(const ast::ForStmt &loop);
        void check_return(const ast::ReturnStmt &stmt);

        // ---- ownership ----
        // expr's value is kept somewhere: a variable, a field, an element, or what's returned
        void note_stored(const ast::Expr &expr);
        void decide_moves(); // at the end of a body, when every use of its variables is known
        void report_implicit_copy(const ast::Expr &expr, std::string what, std::string why,
                                  std::optional<SourceLocation> used_again);
        bool has_own_drop(const Type *type) const; // it or something in it has funct drop
        const Type *uncopyable_part(const Type *type, SourceLocation at);
        const InterfaceType *interface_it_fits(const Type *found, const Type *wanted) const; // Square where a Shape or ?Shape goes
        void keep_as_interface(const ast::Expr &expr, const Type *found, const InterfaceType &interface);
        const Type *check_interface_call(const ast::CallExpr &call, const ast::MemberExpr &member, const InterfaceType &owner);
        const Type *incomparable_part(const Type *type) const;
        void check_comparable(const ast::BinaryExpr &binary, const Type *type);
        void check_drop_method(const ast::FunctionDecl &method, const Type *owner);
        bool is_new_value(const ast::Expr &expr) const; // made here, such as a call's result or an f-string
        bool always_returns(const ast::Stmt &stmt) const;

        // ---- unions and narrowing (Unions.cpp) ----
        // What a condition says about a variable: after if s is Circle, s is a Circle inside, and
        // whatever else it could be in the else
        using Narrowed = std::vector<std::pair<const Symbol *, const Type *>>;
        struct Narrowing {
            Narrowed when_true;
            Narrowed when_false;
        };
        Narrowing narrowing_of(const ast::Expr &condition);
        const Symbol *narrowable(const ast::Expr &expr) const; // a local or parameter, or a field of one
        const Symbol *field_place(const ast::MemberExpr &member) const;
        void forget_fields(const ast::Expr &place); // after place changes, what was known of its fields is gone
        const Type *current_type(const Symbol &symbol) const;  // narrowed or not
        void narrow(const Narrowed &narrowed);
        void forget_narrowing_assigned_in(const ast::Stmt &body); // a loop that changes a variable can't rely on it
        const Type *without(const Type *type, const Type *removed); // the parts of type that aren't in removed
        const Type *common_parts(const Type *type, const Type *kept); // the parts of type that are in kept
        const Type *subset(const Type *whole, const std::vector<const Type *> &parts);
        const Type *part_for_literal(const ast::Expr &expr, const UnionType &type);
        const Type *check_is(const ast::IsExpr &is);
        const Type *check_try(const ast::TryExpr &attempt);
        void check_fail(const ast::FailStmt &stmt);
        const Type *resolve_fails(const ast::FailsType &type);
        void report_ignored_error(const ast::Expr &expr, const Type *type);
        const Type *literal_element_type(const ast::InitListExpr &list);
        const Type *checked_type(const ast::Expr &expr) const;
        void mark_changed(const ast::Expr &target); // the local that target is, or is part of, if any
        void warn_unchanged_vars();
        bool copies_cheaply(const Type *type) const;
        void check_c_callbacks(const ast::CallExpr &call, const FunctionType &function);
        static bool gives_nothing(const Type *type); // void, or void fails E
        const Type *check_else(const ast::ElseExpr &else_expr, const Type *expected);
        static bool always_leaves(const ast::BlockStmt &block); // ends with return, break or continue

        // ---- enums and switch (Switch.cpp) ----
        // What one case covers: a number, a range of them, or a string
        struct Covered {
            __int128 from = 0, to = 0; // inclusive
            std::optional<std::string> text;
            SourceLocation location;
        };
        void resolve_enum_members(const ast::EnumDecl &decl);
        const Type *check_switch(const ast::SwitchExpr &switch_expr, const Type *expected);
        void check_case_pattern(const ast::CasePattern &pattern, const Type *subject, std::vector<Covered> &covered);
        std::optional<Covered> check_enum_case(const ast::CasePattern &pattern, const EnumType &type);
        std::optional<Covered> check_part_case(const ast::CasePattern &pattern, const UnionType &type);
        std::optional<Covered> check_number_case(const ast::CasePattern &pattern, const Type *subject);
        void check_case_result(const ast::SwitchCase &arm, bool gives_value, const Type *&result,
                               std::optional<SourceLocation> &result_from);
        void report_missing_cases(const ast::SwitchExpr &switch_expr, const EnumType &type, const std::vector<Covered> &covered);
        void report_missing_parts(const ast::SwitchExpr &switch_expr, const UnionType &type, const std::vector<Covered> &covered);
        void report_unknown_enum_member(const EnumType &type, std::string_view name, SourceLocation at);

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
        const Type *check_call(const ast::CallExpr &call, const Type *expected);

        // ---- generics ----
        const Type *generic_function_value(const ast::FunctionDecl &function, const ast::NameExpr &name);
        const Type *check_generic_call(const ast::CallExpr &call, const ast::NameExpr &name, const ast::FunctionDecl &function,
                                       const Type *expected = nullptr);
        std::vector<const Type *> infer_type_args(const ast::CallExpr &call, const FunctionType &generic, std::size_t first,
                                                  std::vector<const Type *> &args);
        // List::new(): a function of extend List<T>, with T worked out like a generic function's
        const Type *generic_type_path(const ast::NameExpr &name, const ast::StructDecl &decl, std::string_view function);
        // the types written in max!<i64>, or null when one of them is wrong (already reported)
        std::optional<std::vector<const Type *>> written_type_args(const ast::NameExpr &name, const ast::FunctionDecl &function);
        // that each type given is what its T: Shape asks for; owner is what the types are for
        bool check_bounds(const std::vector<ast::GenericParam> &params, std::string_view owner,
                          const std::vector<const Type *> &args, SourceLocation at, std::size_t first = 0);
        bool check_function_bounds(const ast::FunctionDecl &function, std::string_view owner, const std::vector<const Type *> &args,
                                   SourceLocation at);
        bool is_builtin_interface_met(const ast::InterfaceDecl &interface, const Type *type) const;
        std::string builtin_interface_rule(const ast::InterfaceDecl &interface) const;
        const Instance *instantiate(const ast::FunctionDecl &function, const std::vector<const Type *> &args, SourceLocation at);
        const Type *substitute(const Type *type, const std::vector<const Type *> &args); // T becomes args[T's index]
        void report_argument_count(const ast::CallExpr &call, const FunctionType &function, std::size_t first_param,
                                   std::optional<SourceLocation> declared_at);
        const Type *check_member(const ast::MemberExpr &member);
        const Type *check_index(const ast::IndexExpr &index);
        const Type *check_if_expression(const ast::IfExpr &if_expr, const Type *expected);
        const Type *check_tuple(const ast::TupleExpr &tuple, const Type *expected);
        const Type *check_construct(const ast::ConstructExpr &construct);
        const Type *check_init_list(const ast::InitListExpr &list, const Type *expected);
        const Type *check_lambda(const ast::LambdaExpr &lambda, const Type *expected);
        const Type *check_format(const ast::FormatExpr &format);
        bool can_format(const Type *type, const Type *&blocker);
        void warn_if_meant_as_format(const ast::StringExpr &literal);

        // ---- members: fields, .len, methods, and functions named through a type ----
        void register_method(const Type *owner, const ast::FunctionDecl &function);
        void declare_extend(const ast::ExtendDecl &extend);
        const Instance *instantiate_method(const ast::FunctionDecl &method, const Type *owner, SourceLocation at);
        void instantiate_drops(); // for every List<i32> and such that was used, its drop
        const ast::FunctionDecl *find_method(const Type *owner, std::string_view name) const;
        const Type *member_type(const ast::MemberExpr &member, const Type *object);
        const Type *check_method_call(const ast::CallExpr &call, const ast::MemberExpr &member, const Type *object,
                                      const ast::FunctionDecl &method);
        // The const field that place is in, if any: app.name, app.items[0] and a.b.c all are when
        // name, items or b is const. Null otherwise.
        const ast::StructDecl::Field *const_field_in(const ast::Expr &place, const StructType **owner) const;
        bool report_const_field(const ast::Expr &place, std::string_view what_changes); // true if it was one
        void check_self_can_change(const ast::MemberExpr &member, const ast::FunctionDecl &method);
        const Type *check_generic_method_call(const ast::CallExpr &call, const ast::MemberExpr &member, const Type *object,
                                              const ast::FunctionDecl &method);
        const Type *check_union_method_call(const ast::CallExpr &call, const ast::MemberExpr &member, const Type *object,
                                            const UnionType &owner);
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
        bool fits_in_union(const Type *found, const Type *wanted) const; // every part of found is a part of wanted
        void report_not_narrowed(const ast::Expr &expr, const Type *found, const Type *wanted);
        static std::string place_text(const ast::Expr &expr);
        bool report_member_of_union(const ast::MemberExpr &member, const UnionType &owner);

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
        std::unordered_map<const ast::EnumDecl *, EnumType *> enum_types_; // members are filled in with struct fields
        std::unordered_map<const ast::Decl *, const Type *> decl_types_; // aliases, functions, globals
        std::unordered_set<const ast::AliasDecl *> aliases_being_resolved_; // to catch alias A = @B, alias B = @A
        std::unordered_set<const ast::VarDecl *> globals_being_resolved_;
        std::unordered_set<const ast::FunctionDecl *> results_to_infer_;      // known once their body is checked
        std::unordered_set<const ast::FunctionDecl *> results_being_inferred_; // to catch one that calls itself
        std::unordered_set<const ast::FunctionDecl *> checked_functions_;     // checked early, for their result
        std::unordered_set<const Instance *> instances_being_inferred_;

        // the functions in each type's extend blocks, in the order written
        std::unordered_map<const Type *, std::vector<const ast::FunctionDecl *>> methods_;
        // the methods of extend Pair<A, B>, shared by every Pair
        std::unordered_map<const ast::StructDecl *, std::vector<const ast::FunctionDecl *>> generic_methods_;
        std::unordered_map<const ast::FunctionDecl *, const ast::ExtendDecl *> generic_extends_;
        std::vector<const StructType *> struct_instances_; // with all their types known
        std::unordered_map<const Type *, const Instance *> drop_instances_;
        std::unordered_map<const Type *, StructMethod> text_methods_;
        std::unordered_map<const Type *, StructMethod> copy_methods_;
        std::unordered_map<const ast::AliasDecl *, const ast::StructDecl *> generic_aliases_; // alias List = @list::List

        // for code generation: what ordinary code found, and where it's being written now
        Facts root_facts_;
        Facts *facts_ = &root_facts_;
        const Facts &facts_for(const Instance *in) const { return in ? in->facts : root_facts_; }

        // generics
        std::deque<Instance> instances_; // a deque, so an Instance never moves: codegen keeps pointers
        std::map<std::pair<const ast::FunctionDecl *, std::vector<const Type *>>, Instance *> instance_keys_;
        int instance_depth_ = 0;                         // instances being checked inside each other
        const ast::NameExpr *calling_ = nullptr;          // the callee being checked, which may leave out its types
        const ast::FunctionDecl *generic_callee_ = nullptr; // set when that callee is a generic function
        // which interfaces a type implements, from extend Circle: Shape
        std::set<std::pair<const Type *, const ast::InterfaceDecl *>> implementations_;
        std::map<std::pair<const Type *, const ast::InterfaceDecl *>, std::vector<StructMethod>> interface_tables_;
        std::unordered_map<const ast::GenericParam *, std::vector<const ast::InterfaceDecl *>> bounds_; // T: Shape
        mutable std::unordered_map<const Type *, bool> needs_drop_; // worked out once for each type
        std::unordered_map<const Symbol *, const Type *> narrowed_; // variables narrowed at the point being checked
        // p.name, narrowed as a variable is: a symbol of its own stands for it
        struct FieldPlace {
            Symbol symbol;
            const Symbol *root;
            std::string path; // name, or inner.name
        };
        mutable std::deque<FieldPlace> field_places_;
        std::unordered_set<const ast::Expr *> shorthand_values_; // word in @Count { word, times }
        mutable std::map<std::pair<const Symbol *, std::string>, const FieldPlace *> field_place_keys_;
        mutable std::unordered_map<const Symbol *, const FieldPlace *> field_place_of_;

        // the function or lambda whose body is being checked
        struct Body {
            const Type *result = nullptr; // null while it's still being worked out from `= expr`
            const ast::TypeExpr *written_result = nullptr;
            int loop_depth = 0;

            // for deciding moves: every read of each local variable, in the order they happen
            struct Read {
                std::size_t order;
                int loop_depth;
                bool in_defer; // runs at the end of the block, after everything written below it
                SourceLocation at;
            };
            struct Local {
                int loop_depth = 0;   // where it was declared
                bool may_own = false; // it was given something other than a literal, so copying it costs
                std::vector<Read> reads;
            };
            struct StoredRead {
                const ast::NameExpr *name;
                const ast::Variable *variable;
                std::size_t order;
                bool leaves = false; // in a return: nothing after it runs, but a defer
            };
            std::unordered_map<const ast::Variable *, Local> locals;
            std::unordered_map<const ast::NameExpr *, std::pair<const ast::Variable *, std::size_t>> reads; // by order
            std::vector<StoredRead> stored;
            std::size_t next_order = 0;
            bool returning = false; // checking what a return gives back
            bool in_defer = false;
            bool in_typeof = false; // in @typeof(x), which is never run
            // var x = ...: each one, with where var is written, and those that are ever changed
            std::vector<std::pair<const ast::Variable *, SourceLocation>> vars;
            std::unordered_set<const ast::Variable *> changed;
        };
        Body body_;
        std::unordered_set<const ast::Variable *> warned_unchanged_;
        std::unordered_set<const ast::Variable *> used_; // locals read anywhere, lambdas included

        // const label @str, given its value later: whether it's set at the point being checked
        struct Late {
            enum class State { Unset, Set, Maybe } state = State::Unset;
            int loop_depth = 0; // where it was declared: set in a loop inside that, it would be set again
            SourceLocation set_at;
            bool reported = false; // read too early once already: once is enough
        };
        using LateStates = std::unordered_map<const Symbol *, Late>;
        LateStates late_;

        // the lambdas being checked, innermost last, and what each takes from around it
        struct LambdaContext {
            const ast::LambdaExpr *lambda;
            const Scope *edge;
            std::vector<Capture> captures;
            std::vector<const ast::Variable *> shared_variables; // changed through it, for never-changed
        };
        std::vector<LambdaContext> lambdas_;
        const Type *capture(const Symbol &symbol, const ast::NameExpr &name);
        bool declared_within(const Symbol &symbol, const Scope *edge) const;
        bool is_copied_capture(const ast::Expr &target) const; // x in a lambda that has a copy of x
        // after code that may or may not run: what it set may be set
        void maybe_ran(const LateStates &before);
        // after branches that meet again; those that always leave aren't given
        void merge_late(const LateStates &before, const std::vector<LateStates> &branches);
        bool check_late_assign(const ast::AssignStmt &assign); // true if it was one, checked
        void check_late_read(const Symbol &symbol, const ast::NameExpr &name);
    };
} // namespace eliz::sema
