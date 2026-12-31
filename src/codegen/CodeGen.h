#pragma once

#include "ast/Ast.h"
#include "codegen/Types.h"
#include "sema/Checker.h"
#include "support/Diagnostic.h"
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <map>
#include <memory>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace eliz::codegen {
    // Turns checked files into one LLVM module: the whole program, the library files included.
    class CodeGen {
    public:
        CodeGen(llvm::LLVMContext &context, const llvm::DataLayout &layout, const sema::Checker &checker,
                Diagnostics &diags);

        // entry is the file whose main starts the program; runtime is esl/string, which f-strings
        // are built with (null if it didn't load)
        std::unique_ptr<llvm::Module> generate(std::span<const sema::SourceUnit> units, const ast::File &entry,
                                               const ast::File *runtime);

    private:
        // A variable or parameter: where it's stored, and its type
        struct Local {
            llvm::Value *address;
            const sema::Type *type;
        };

        // What a block does when it ends: run a defer, or drop a variable that owns memory
        struct Cleanup {
            const ast::Stmt *defer = nullptr;
            llvm::Value *address = nullptr; // the variable to drop, when it isn't a defer
            const sema::Type *type = nullptr;
        };

        // One block's names, and its cleanups, in the order they were added
        struct BlockScope {
            std::unordered_map<std::string_view, Local> locals;
            std::vector<Cleanup> cleanups;
        };

        // A new value that nothing keeps, such as f"..." passed to println: dropped when its
        // statement is done
        struct Temporary {
            llvm::Value *address;
            const sema::Type *type;
        };

        struct Loop {
            llvm::BasicBlock *continue_to; // where continue goes: the condition
            llvm::BasicBlock *break_to;    // where break goes: after the loop
            std::size_t scope_depth;       // the scopes outside the loop, which break doesn't leave
        };

        // The function or lambda being generated. A lambda inside a function gets its own, and the
        // function's comes back after it.
        struct FunctionState {
            llvm::Function *function = nullptr;
            const sema::Type *result = nullptr;
            bool reported_generics = false; // once per function is enough
            std::vector<BlockScope> scopes;
            std::vector<Loop> loops;
            std::vector<std::vector<Temporary>> temporaries; // one list for each statement being generated
        };

        // ---- declarations ----
        void declare_function(const ast::FunctionDecl &function, std::string name);
        void declare_global(const ast::VarDecl &global, std::string name);
        void emit_function(const ast::FunctionDecl &function);
        void emit_body(const ast::FunctionDecl &function, llvm::Function *into, const sema::FunctionType &type);
        void emit_instances(); // generic functions, one copy for each set of types
        void emit_global_initialisers(std::span<const sema::SourceUnit> units);
        void emit_program_main(const ast::FunctionDecl &main);
        bool can_generate(const ast::FunctionDecl &function) const;

        // ---- functions and statements ----
        void begin_function(FunctionState &state, llvm::Function *function, const sema::Type *result);
        void finish_function();
        llvm::AllocaInst *create_local(llvm::Type *type, std::string_view name); // in the entry block
        void declare_local(std::string_view name, llvm::Value *address, const sema::Type *type);
        const Local *find_local(std::string_view name) const;
        bool block_is_open() const; // false after a return, break or continue
        void emit_statement(const ast::Stmt &stmt);
        void emit_block(const ast::BlockStmt &block);
        void emit_variable(const ast::Variable &variable);
        void emit_assign(const ast::AssignStmt &assign);
        void emit_if(const ast::IfStmt &if_stmt);
        void emit_while(const ast::WhileStmt &while_stmt);
        void emit_unpack(const ast::UnpackStmt &unpack);
        void emit_range_loop(const ast::ForStmt &loop);
        void emit_list_loop(const ast::ForStmt &loop);
        void emit_text_loop(const ast::ForStmt &loop);
        llvm::Function *runtime_function(std::string_view name);
        void emit_loop_body(const ast::ForStmt &loop, llvm::BasicBlock *next, llvm::BasicBlock *after, llvm::Value *value,
                            llvm::Value *position);
        void emit_return(const ast::ReturnStmt &stmt);
        void run_cleanups_down_to(std::size_t depth); // the cleanups of every scope deeper than depth
        // Around a statement, a condition, or one side of && or an if: the temporaries made in
        // between are dropped at the end
        void begin_temporaries();
        void end_temporaries();
        void keep_temporaries();
        llvm::Value *program_arguments(llvm::Value *count, llvm::Value *values);
        void check_in_range(llvm::Value *at, llvm::Value *length, SourceLocation where);
        void check_divisor(TokenKind op, llvm::Value *divisor, const sema::Type &type, SourceLocation where);

        // ---- expressions ----
        llvm::Value *emit_value(const ast::Expr &expr);
        llvm::Value *emit_value_by_kind(const ast::Expr &expr, const sema::Type &type);
        llvm::Value *emit_stored(const ast::Expr &expr, const sema::Type &type, sema::Store store); // moved or copied
        llvm::Value *emit_value_as(const ast::Expr &expr, const sema::Type &type); // converted if it isn't already
        llvm::Value *emit_address(const ast::Expr &expr); // where a place is; a temporary for any other value
        llvm::Value *emit_literal(const ast::Expr &expr, const sema::Type &type);
        llvm::Value *emit_name(const ast::NameExpr &name);
        llvm::Value *emit_unary(const ast::UnaryExpr &unary);
        llvm::Value *emit_binary(const ast::BinaryExpr &binary);
        llvm::Value *emit_logical(const ast::BinaryExpr &binary); // && and ||, which may skip the right side
        llvm::Value *emit_arithmetic(TokenKind op, llvm::Value *lhs, llvm::Value *rhs, const sema::Type &type);
        llvm::Value *emit_comparison(TokenKind op, llvm::Value *lhs, llvm::Value *rhs, const sema::Type &type);
        llvm::Value *emit_call(const ast::CallExpr &call);
        std::vector<llvm::Value *> emit_arguments(const ast::CallExpr &call, const sema::FunctionType &function,
                                                  std::size_t first_param, bool for_c = false);
        llvm::Value *emit_member(const ast::MemberExpr &member);
        llvm::Value *emit_if_expression(const ast::IfExpr &if_expr);
        llvm::Value *emit_tuple(const ast::TupleExpr &tuple);
        llvm::Value *emit_construct(const ast::ConstructExpr &construct);
        llvm::Value *emit_init_list(const ast::InitListExpr &list);
        llvm::Value *emit_lambda(const ast::LambdaExpr &lambda);
        llvm::Function *emit_lambda_code(const ast::LambdaExpr &lambda);
        llvm::Function *lambda_drop(const ast::LambdaExpr &lambda, llvm::StructType *taken_type, const std::vector<sema::Capture> &captures);
        llvm::Value *function_value(llvm::Function *plain, const sema::FunctionType &type);
        llvm::Value *c_callback(const ast::Expr &expr);
        llvm::Value *emit_format(const ast::FormatExpr &format);
        void emit_format_value(llvm::Value *text_builder, const ast::FormatExpr::Part &part, const sema::Type &text);
        void emit_format_text(llvm::Value *text_builder, llvm::Value *value, const sema::Type &type, std::optional<std::uint32_t> decimals,
                              bool inside = false);
        llvm::Function *format_function(const sema::Type &type);
        llvm::Value *emit_union_call(const ast::CallExpr &call, const std::vector<sema::PartMethod> &parts);
        llvm::Function *builder_method(std::string_view name); // string::Builder's, for f-strings
        llvm::Value *make_slice(const sema::Type &element, std::span<llvm::Value *const> values);
        llvm::Value *make_str(llvm::Value *bytes, llvm::Value *count);
        llvm::Value *c_string_to_str(llvm::Value *c_string); // counts the bytes up to the \0

        // ---- conversions ----
        llvm::Value *convert(llvm::Value *value, const sema::Type &from, const sema::Type &to);
        llvm::Value *to_index(llvm::Value *value, const sema::Type &type); // any integer, as an i64

        // A function from the C library, such as strlen, declared the first time it's needed
        llvm::FunctionCallee c_function(std::string_view name, llvm::Type *result, std::vector<llvm::Type *> params);
        llvm::Function *str_equal(); // made the first time a == compares two str
        const sema::InterfaceType *interface_place(const sema::Type &from, const sema::Type &to) const;
        llvm::Value *keep_as_interface(llvm::Value *value, const sema::Type &from, const sema::Type &to, bool lent);
        llvm::Value *emit_argument(const ast::Expr &arg, const sema::Type &param);
        llvm::FunctionType *interface_method_type(const sema::FunctionType &type);
        llvm::Constant *interface_table(const sema::Type &from, const sema::InterfaceType &interface);
        llvm::Value *emit_interface_call(const ast::CallExpr &call, std::size_t index);
        void drop_interface(llvm::IRBuilder<> &build, llvm::Function *function, llvm::Value *address, const sema::InterfaceType &type);
        llvm::Value *copy_interface(llvm::IRBuilder<> &build, llvm::Function *function, llvm::Value *value);
        llvm::Value *emit_equality(const ast::BinaryExpr &binary, const sema::Type &lhs_type, const sema::Type &rhs_type);
        llvm::Function *equal_function(const sema::Type &type);
        llvm::Function *enum_names(const sema::Type &type); // a member's name, for f"{direction}"

        // ---- switch (Switch.cpp) ----
        llvm::Value *emit_switch(const ast::SwitchExpr &switch_expr); // the value, or null on its own line
        llvm::Value *case_matches(const ast::SwitchCase &arm, llvm::Value *subject, const sema::Type &type);
        void emit_case(const ast::SwitchCase &arm, llvm::AllocaInst *result, const sema::Type *result_type);

        // ---- unions (Unions.cpp) ----
        llvm::Value *payload_address(llvm::Value *address, const sema::UnionType &type);
        llvm::AllocaInst *union_in_memory(const sema::UnionType &type, llvm::Value *value); // zeroed if value is null
        llvm::Value *wrap_in_union(llvm::Value *value, const sema::Type &part, const sema::UnionType &into);
        llvm::Value *convert_union(llvm::Value *value, const sema::UnionType &from, const sema::UnionType &to);
        llvm::Value *narrow_union(llvm::Value *value, const sema::UnionType &from, const sema::Type &to);
        llvm::Value *holds(llvm::Value *union_value, const sema::UnionType &type, const sema::Type &wanted);
        static const sema::Type *null_part(const sema::UnionType &type);
        llvm::Value *emit_is(const ast::IsExpr &is);
        llvm::Value *emit_null_check(const ast::BinaryExpr &binary);
        llvm::Value *emit_else(const ast::ElseExpr &else_expr);
        llvm::Value *emit_try(const ast::TryExpr &attempt);
        void emit_fail(const ast::FailStmt &stmt);
        llvm::Value *succeeded(const sema::UnionType &type);
        bool gives_nothing() const; // the function being generated has no value to return, though it may fail
        // a variable or a field of one that the checker narrowed: where it is, its declared union, and what it was narrowed to
        struct NarrowedPlace {
            llvm::Value *address;
            const sema::UnionType *whole;
            const sema::Type *narrowed;
        };
        std::optional<NarrowedPlace> narrowed_place(const ast::Expr &expr);
        llvm::Value *field_address(const ast::MemberExpr &member);
        llvm::Value *emit_items(const sema::LoopSource &source, const ast::Expr &object);
        llvm::Value *emit_slice(const ast::SliceExpr &slice);
        void check_range_in(llvm::Value *from, llvm::Value *to, llvm::Value *length, SourceLocation where);
        llvm::Value *load_narrowed(const NarrowedPlace &place);
        void drop_union(llvm::IRBuilder<> &build, llvm::Function *function, llvm::Value *address, const sema::UnionType &type);
        llvm::Value *copy_union(llvm::IRBuilder<> &build, llvm::Function *function, llvm::Value *address, const sema::UnionType &type);

        void report_unsupported(std::string_view what, SourceLocation at);

        // ---- memory: values that own it ----
        // eliz.drop.T frees what a T owns; eliz.copy.T makes a T that owns copies of it. Both take
        // the value's address, and are made the first time a type needs them.
        llvm::Function *drop_function(const sema::Type &type);
        void define_builtin_instance(const sema::Instance &instance, llvm::Function *into);
        llvm::Function *copy_function(const sema::Type &type);
        void drop(llvm::Value *address, const sema::Type &type);
        llvm::Value *str_length(llvm::Value *text); // .len, without the bit that says it owns its bytes
        void define_builtin(const ast::FunctionDecl &function, llvm::Function *into); // #(builtin) in the library

        // What the checker found, in the generic instance being generated, if any
        const sema::Type *type_of(const ast::Expr &expr) const { return checker_.type_of(expr, instance_); }
        const sema::Type *type_of(const ast::Decl &decl) const { return checker_.type_of(decl); }
        const sema::Type *written_type(const ast::TypeExpr &type) const { return checker_.written_type(type, instance_); }
        const sema::Type *variable_type(const ast::Variable &variable) const { return checker_.variable_type(variable, instance_); }
        sema::LoopTypes loop_types(const ast::ForStmt &loop) const { return checker_.loop_types(loop, instance_); }
        const ast::Decl *declaration_of(const ast::NameExpr &name) const { return checker_.declaration_of(name, instance_); }
        const ast::FunctionDecl *method_called(const ast::CallExpr &call) const { return checker_.method_called(call, instance_); }
        llvm::Function *instance_function(const ast::NameExpr &name) const; // max in max(3, 9); null if it isn't generic

        llvm::LLVMContext &context_;
        const llvm::DataLayout layout_; // a copy: the target gives out temporaries
        const sema::Checker &checker_;
        Diagnostics &diags_;
        std::unique_ptr<llvm::Module> module_;
        llvm::IRBuilder<> builder_;
        TypeLowering types_;

        std::unordered_map<const ast::Decl *, llvm::Function *> functions_; // functions and methods
        std::unordered_map<const ast::Decl *, llvm::GlobalVariable *> globals_;
        std::unordered_map<const sema::Instance *, llvm::Function *> instance_functions_;
        std::unordered_map<const sema::Type *, llvm::Function *> drop_functions_;
        std::unordered_map<const sema::Type *, llvm::Function *> copy_functions_;
        std::unordered_map<const sema::Type *, llvm::Function *> equal_functions_;
        std::map<std::pair<const sema::Type *, const sema::InterfaceType *>, llvm::Constant *> interface_tables_;
        std::unordered_map<const sema::Type *, llvm::Function *> format_functions_;
        std::unordered_map<const ast::Decl *, std::string> name_prefixes_; // app. or io., for instances' names
        const sema::Instance *instance_ = nullptr; // the generic instance being generated
        llvm::Function *str_equal_ = nullptr;
        std::unordered_map<const sema::Type *, llvm::Function *> enum_names_;
        const ast::File *runtime_ = nullptr;
        std::unordered_map<std::string_view, llvm::Function *> builder_methods_;
        llvm::Function *globals_init_ = nullptr; // sets globals whose values aren't known until the program runs
        FunctionState *current_ = nullptr;
        std::size_t lambda_count_ = 0;
        std::map<std::pair<const ast::LambdaExpr *, const sema::Instance *>, llvm::Function *> lambda_code_; // in each generic copy
        std::unordered_map<llvm::Function *, llvm::Function *> value_wrappers_;
    };
} // namespace eliz::codegen
