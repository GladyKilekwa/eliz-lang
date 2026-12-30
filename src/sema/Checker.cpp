#include "sema/Checker.h"

#include <format>

namespace eliz::sema {
    void Checker::check(const ast::File &file) {
        Scope file_scope;
        scope_ = &file_scope;

        // Two passes, so a function can call one declared further down the file.
        declare_top_level(file);
        for (const auto &decl : file.decls)
            if (decl) check_declaration(*decl);

        scope_ = nullptr; // file_scope dies here
    }

    bool Checker::declare(Scope &scope, Symbol symbol) {
        const Symbol *earlier = scope.declare(symbol);
        if (!earlier) return true;

        diags_.report(Diagnostic::error("duplicate-name", std::format("'{}' is already declared", symbol.name))
                          .primary(symbol.location, "declared again here")
                          .related(earlier->location, "first declared here"));
        return false;
    }

    void Checker::declare_local(Symbol symbol) {
        // look before declaring, or we'd find the new one
        const Symbol *hidden = nullptr;
        if (scope_->parent()) hidden = scope_->parent()->find(symbol.name);

        if (!declare(*scope_, symbol)) return; // a duplicate is already an error

        // hiding a function or global is common and harmless; hiding a local is often a mistake
        if (!hidden) return;
        const bool hides_parameter = hidden->kind == Symbol::Kind::Parameter;
        const bool hides_variable = hidden->kind == Symbol::Kind::Variable;
        if (!hides_parameter && !hides_variable) return;

        const std::string_view what = hides_parameter ? "parameter" : "variable";
        diags_.report(Diagnostic::warning("shadowed-name", std::format("'{}' hides a {} with the same name", symbol.name, what))
                          .primary(symbol.location, std::format("from here on, '{}' means this one", symbol.name))
                          .related(hidden->location, std::format("the {}", what))
                          .suggest("rename one of them if you didn't mean to hide it"));
    }

    void Checker::declare_top_level(const ast::File &file) {
        for (const auto &decl : file.decls) {
            if (!decl) continue;

            Symbol::Kind kind;
            switch (decl->kind) {
                case ast::Decl::Kind::Function: kind = Symbol::Kind::Function; break;
                case ast::Decl::Kind::Struct: kind = Symbol::Kind::Struct; break;
                case ast::Decl::Kind::Interface: kind = Symbol::Kind::Interface; break;
                case ast::Decl::Kind::Alias: kind = Symbol::Kind::Alias; break;
                case ast::Decl::Kind::Var: kind = Symbol::Kind::Global; break;
                case ast::Decl::Kind::Extend: continue; // adds methods to a type; declares no name
            }
            declare(*scope_, Symbol{.kind = kind, .name = decl->name, .location = decl->name_location});
        }
    }

    void Checker::check_declaration(const ast::Decl &decl) {
        switch (decl.kind) {
            case ast::Decl::Kind::Function:
                check_function(*ast::as<ast::FunctionDecl>(&decl));
                break;
            case ast::Decl::Kind::Extend:
                for (const auto &function : ast::as<ast::ExtendDecl>(&decl)->functions)
                    if (function) check_function(*function);
                break;
            case ast::Decl::Kind::Var: {
                const auto &value = ast::as<ast::VarDecl>(&decl)->variable.value;
                if (value) check_expression(*value);
                break;
            }
            case ast::Decl::Kind::Alias: {
                const auto &target = ast::as<ast::AliasDecl>(&decl)->target;
                if (target) check_name(*target);
                break;
            }
            case ast::Decl::Kind::Struct:
            case ast::Decl::Kind::Interface:
                break; // only types inside, and types aren't checked yet
        }
    }

    void Checker::check_function(const ast::FunctionDecl &function) {
        if (!function.body) return; // declared only, as with C functions

        // the parameters live in their own scope, around the body's block
        Scope parameters(scope_);
        Scope *outer = scope_;
        scope_ = &parameters;

        for (const auto &param : function.params) {
            declare(parameters, Symbol{.kind = Symbol::Kind::Parameter, .name = param.name, .location = param.name_location});
        }
        check_statement(*function.body);

        scope_ = outer;
    }

    void Checker::check_block(const ast::BlockStmt &block) {
        Scope inner(scope_);
        Scope *outer = scope_;
        scope_ = &inner;

        for (const auto &stmt : block.statements)
            if (stmt) check_statement(*stmt);

        scope_ = outer;
    }

    void Checker::check_statement(const ast::Stmt &stmt) {
        switch (stmt.kind) {
            case ast::Stmt::Kind::Block:
                check_block(*ast::as<ast::BlockStmt>(&stmt));
                break;
            case ast::Stmt::Kind::Expr: {
                const auto &expr = ast::as<ast::ExprStmt>(&stmt)->expr;
                if (expr) check_expression(*expr);
                break;
            }
            case ast::Stmt::Kind::Var: {
                // the value first, so `var x = x` can't see the x it declares
                const auto &variable = ast::as<ast::VarStmt>(&stmt)->variable;
                if (variable.value) check_expression(*variable.value);
                declare_local(Symbol{.kind = Symbol::Kind::Variable, .name = variable.name, .location = variable.name_location});
                break;
            }
            case ast::Stmt::Kind::Assign: {
                const auto *assign = ast::as<ast::AssignStmt>(&stmt);
                if (assign->target) check_expression(*assign->target);
                if (assign->value) check_expression(*assign->value);
                break;
            }
            case ast::Stmt::Kind::If: {
                const auto *if_stmt = ast::as<ast::IfStmt>(&stmt);
                if (if_stmt->condition) check_expression(*if_stmt->condition);
                if (if_stmt->then_branch) check_block(*if_stmt->then_branch);
                if (if_stmt->else_branch) check_statement(*if_stmt->else_branch);
                break;
            }
            case ast::Stmt::Kind::While: {
                const auto *while_stmt = ast::as<ast::WhileStmt>(&stmt);
                if (while_stmt->condition) check_expression(*while_stmt->condition);
                if (while_stmt->body) check_block(*while_stmt->body);
                break;
            }
            case ast::Stmt::Kind::Return: {
                const auto &value = ast::as<ast::ReturnStmt>(&stmt)->value;
                if (value) check_expression(*value);
                break;
            }
            case ast::Stmt::Kind::Defer: {
                const auto &body = ast::as<ast::DeferStmt>(&stmt)->body;
                if (body) check_statement(*body);
                break;
            }
            case ast::Stmt::Kind::Break:
            case ast::Stmt::Kind::Continue:
                break;
        }
    }

    void Checker::check_expression(const ast::Expr &expr) {
        // checks each sub-expression that is there; the parser leaves null where it gave up
        const auto check = [&](const ast::Ptr<ast::Expr> &child) {
            if (child) check_expression(*child);
        };

        switch (expr.kind) {
            case ast::Expr::Kind::Integer:
            case ast::Expr::Kind::Float:
            case ast::Expr::Kind::String:
            case ast::Expr::Kind::Char:
            case ast::Expr::Kind::Bool:
            case ast::Expr::Kind::Null:
            case ast::Expr::Kind::Sizeof:
                break;

            case ast::Expr::Kind::Name:
                check_name(*ast::as<ast::NameExpr>(&expr));
                break;
            case ast::Expr::Kind::Unary:
                check(ast::as<ast::UnaryExpr>(&expr)->operand);
                break;
            case ast::Expr::Kind::Binary: {
                const auto *binary = ast::as<ast::BinaryExpr>(&expr);
                check(binary->lhs);
                check(binary->rhs);
                break;
            }
            case ast::Expr::Kind::Call: {
                const auto *call = ast::as<ast::CallExpr>(&expr);
                check(call->callee);
                for (const auto &arg : call->args) check(arg);
                break;
            }
            case ast::Expr::Kind::Member:
                check(ast::as<ast::MemberExpr>(&expr)->object); // the member itself needs types
                break;
            case ast::Expr::Kind::Index: {
                const auto *index = ast::as<ast::IndexExpr>(&expr);
                check(index->object);
                check(index->index);
                break;
            }
            case ast::Expr::Kind::If: {
                const auto *if_expr = ast::as<ast::IfExpr>(&expr);
                check(if_expr->condition);
                check(if_expr->then_value);
                check(if_expr->else_value);
                break;
            }
            case ast::Expr::Kind::Tuple:
                for (const auto &element : ast::as<ast::TupleExpr>(&expr)->elements) check(element);
                break;
            case ast::Expr::Kind::Construct:
                for (const auto &arg : ast::as<ast::ConstructExpr>(&expr)->args) check(arg);
                break;
            case ast::Expr::Kind::InitList:
                for (const auto &element : ast::as<ast::InitListExpr>(&expr)->elements) check(element.value);
                break;
        }
    }

    void Checker::check_name(const ast::NameExpr &name) {
        // A::b names something inside a module or type; those come with imports and types.
        if (name.path.size() != 1) return;

        const std::string_view text = name.path[0];
        if (scope_->find(text)) return;

        auto unknown = Diagnostic::error("unknown-name", std::format("unknown name '{}'", text)).primary(name.location);
        if (const Symbol *close = scope_->closest(text)) {
            // a guess, so a "try:" and not a "fix:"
            unknown.related(close->location, std::format("'{}' is declared here", close->name))
                .suggest(std::format("did you mean '{}'?", close->name), {{name.location, std::string(close->name)}});
        }
        diags_.report(std::move(unknown));
    }
} // namespace eliz::sema
