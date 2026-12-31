// Unions, and narrowing: after a check such as if s is Circle, the checker knows which part a
// variable holds, and lets it be used as that part.
#include "sema/Checker.h"
#include <algorithm>
#include <format>
#include <functional>
#include <unordered_set>

namespace eliz::sema {
    namespace {
        // The variables a loop body sets with =, wherever in it
        void collect_assigned(const ast::Stmt &stmt, std::unordered_set<std::string_view> &names) {
            const auto in_block = [&](const ast::BlockStmt *block) {
                if (!block) return;
                for (const auto &inner : block->statements)
                    if (inner) collect_assigned(*inner, names);
            };
            switch (stmt.kind) {
                case ast::Stmt::Kind::Assign: {
                    const auto &assign = *ast::as<ast::AssignStmt>(&stmt);
                    const auto *name = ast::as<ast::NameExpr>(assign.target.get());
                    if (assign.op == TokenKind::Eq && name && name->path.size() == 1) names.insert(name->path[0]);
                    break;
                }
                case ast::Stmt::Kind::Block: in_block(ast::as<ast::BlockStmt>(&stmt)); break;
                case ast::Stmt::Kind::If: {
                    const auto &if_stmt = *ast::as<ast::IfStmt>(&stmt);
                    in_block(if_stmt.then_branch.get());
                    if (if_stmt.else_branch) collect_assigned(*if_stmt.else_branch, names);
                    break;
                }
                case ast::Stmt::Kind::While: in_block(ast::as<ast::WhileStmt>(&stmt)->body.get()); break;
                case ast::Stmt::Kind::For: in_block(ast::as<ast::ForStmt>(&stmt)->body.get()); break;
                case ast::Stmt::Kind::Defer:
                    if (const auto &body = ast::as<ast::DeferStmt>(&stmt)->body) collect_assigned(*body, names);
                    break;
                case ast::Stmt::Kind::Expr: {
                    // a switch on its own line has blocks of its own
                    const auto *switch_expr = ast::as<ast::SwitchExpr>(ast::as<ast::ExprStmt>(&stmt)->expr.get());
                    if (switch_expr)
                        for (const auto &arm : switch_expr->cases) in_block(arm.body.get());
                    break;
                }
                default:
                    break;
            }
        }

        template <typename List> void append(List &to, const List &from) {
            to.insert(to.end(), from.begin(), from.end());
        }
    } // namespace

    bool Checker::always_leaves(const ast::BlockStmt &block) {
        if (block.statements.empty() || !block.statements.back()) return false;
        const auto kind = block.statements.back()->kind;
        return kind == ast::Stmt::Kind::Return || kind == ast::Stmt::Kind::Break || kind == ast::Stmt::Kind::Continue;
    }

    const Type *Checker::narrowed_type(const ast::NameExpr &name, const Instance *in) const {
        const auto &reads = facts_for(in).narrowed_reads;
        const auto found = reads.find(&name);
        return found != reads.end() ? found->second : nullptr;
    }

    // ---- what conditions say ----------------------------------------------------------------

    const Symbol *Checker::narrowable(const ast::Expr &expr) const {
        const auto *name = ast::as<ast::NameExpr>(&expr);
        if (!name || name->path.size() != 1) return nullptr;
        bool outside_lambda = false;
        const Symbol *symbol = scope_->find(name->path[0], &outside_lambda);
        if (!symbol || outside_lambda) return nullptr;
        if (symbol->kind != Symbol::Kind::Variable && symbol->kind != Symbol::Kind::Parameter) return nullptr;
        return current_type(*symbol)->kind == Type::Kind::Union ? symbol : nullptr;
    }

    const Type *Checker::current_type(const Symbol &symbol) const {
        const auto found = narrowed_.find(&symbol);
        return found != narrowed_.end() ? found->second : symbol.type;
    }

    Checker::Narrowing Checker::narrowing_of(const ast::Expr &condition) {
        if (const auto *is = ast::as<ast::IsExpr>(&condition)) {
            const Symbol *symbol = is->value ? narrowable(*is->value) : nullptr;
            if (!symbol || !is->type) return {};
            const Type *tested = written_type(*is->type);
            const Type *now = current_type(*symbol);
            return {.when_true = {{symbol, common_parts(now, tested)}}, .when_false = {{symbol, without(now, tested)}}};
        }

        if (const auto *unary = ast::as<ast::UnaryExpr>(&condition); unary && unary->op == TokenKind::Bang && unary->operand) {
            const Narrowing inner = narrowing_of(*unary->operand);
            return {.when_true = inner.when_false, .when_false = inner.when_true};
        }

        const auto *binary = ast::as<ast::BinaryExpr>(&condition);
        if (!binary || !binary->lhs || !binary->rhs) return {};

        if (binary->op == TokenKind::AmpAmp || binary->op == TokenKind::PipePipe) {
            const Narrowing left = narrowing_of(*binary->lhs);
            const Narrowing right = narrowing_of(*binary->rhs);
            Narrowing both;
            // a && b: both are true inside; a || b: both are false in the else
            if (binary->op == TokenKind::AmpAmp) {
                append(both.when_true, left.when_true);
                append(both.when_true, right.when_true);
            } else {
                append(both.when_false, left.when_false);
                append(both.when_false, right.when_false);
            }
            return both;
        }

        // x == null and x != null, either way round
        if (binary->op != TokenKind::EqEq && binary->op != TokenKind::BangEq) return {};
        const ast::Expr *other = nullptr;
        if (binary->rhs->kind == ast::Expr::Kind::Null) other = binary->lhs.get();
        if (binary->lhs->kind == ast::Expr::Kind::Null) other = binary->rhs.get();
        const Symbol *symbol = other ? narrowable(*other) : nullptr;
        if (!symbol) return {};
        const Type *now = current_type(*symbol);
        const Narrowing is_null{.when_true = {{symbol, types_.null_type()}}, .when_false = {{symbol, without(now, types_.null_type())}}};
        if (binary->op == TokenKind::EqEq) return is_null;
        return {.when_true = is_null.when_false, .when_false = is_null.when_true};
    }

    void Checker::narrow(const Narrowed &narrowed) {
        for (const auto &[symbol, type] : narrowed) narrowed_[symbol] = type;
    }

    void Checker::forget_narrowing_assigned_in(const ast::Stmt &body) {
        std::unordered_set<std::string_view> assigned;
        collect_assigned(body, assigned);
        std::erase_if(narrowed_, [&](const auto &entry) { return assigned.contains(entry.first->name); });
    }

    const Type *Checker::without(const Type *type, const Type *removed) {
        const auto gone = parts_of(removed);
        std::vector<const Type *> kept;
        for (const Type *part : parts_of(type))
            if (std::ranges::find(gone, part) == gone.end()) kept.push_back(part);
        return kept.empty() ? type : types_.union_of(kept); // nothing left: the code there can't run anyway
    }

    const Type *Checker::common_parts(const Type *type, const Type *kept) {
        const auto wanted = parts_of(kept);
        std::vector<const Type *> common;
        for (const Type *part : parts_of(type))
            if (std::ranges::find(wanted, part) != wanted.end()) common.push_back(part);
        return common.empty() ? type : types_.union_of(common);
    }

    // var x @i32 | str = 5: the 5 is an i32, the part a number fits
    const Type *Checker::part_for_literal(const ast::Expr &expr, const UnionType &type) {
        const auto first = [&](const std::function<bool(const Type *)> &fits) -> const Type * {
            for (const Type *part : type.parts)
                if (fits(part)) return part;
            return nullptr;
        };
        const auto kind_is = [](Type::Kind kind) { return [kind](const Type *part) { return part->kind == kind; }; };

        switch (expr.kind) {
            case ast::Expr::Kind::Integer: {
                if (type.index_of(types_.builtin("i32"))) return types_.builtin("i32");
                if (const Type *integer = first(kind_is(Type::Kind::Integer))) return integer;
                return first(kind_is(Type::Kind::Float));
            }
            case ast::Expr::Kind::Unary: {
                const auto &operand = ast::as<ast::UnaryExpr>(&expr)->operand;
                return operand ? part_for_literal(*operand, type) : nullptr; // -1
            }
            case ast::Expr::Kind::Float: return first(kind_is(Type::Kind::Float));
            case ast::Expr::Kind::String: {
                if (type.index_of(types_.str())) return types_.str();
                return first(kind_is(Type::Kind::Pointer));
            }
            case ast::Expr::Kind::Char: {
                if (const Type *rune = first(kind_is(Type::Kind::Rune))) return rune;
                return first(kind_is(Type::Kind::Integer));
            }
            case ast::Expr::Kind::Bool: return first(kind_is(Type::Kind::Bool));
            case ast::Expr::Kind::Null: {
                if (type.index_of(types_.null_type())) return types_.null_type();
                return first(kind_is(Type::Kind::Pointer));
            }
            case ast::Expr::Kind::Lambda: return first(kind_is(Type::Kind::Function));
            default:
                return &type; // anything else has a type of its own, and is fitted in afterwards
        }
    }

    // ---- is and else ------------------------------------------------------------------------

    const Type *Checker::check_is(const ast::IsExpr &is) {
        const Type *value = check_child(is.value);
        const Type *tested = is.type ? resolve_type(*is.type) : types_.error();
        if (is_error(value) || is_error(tested)) return types_.bool_type();

        if (value->kind != Type::Kind::Union) {
            diags_.report(Diagnostic::error("not-a-union", std::format("this is always '{}', so there's nothing to check", to_string(*value)))
                              .primary(is.value->span)
                              .because("is asks which part of a union a value holds"));
            return types_.bool_type();
        }
        const auto &parts = static_cast<const UnionType *>(value)->parts;
        const bool any_part = std::ranges::any_of(parts_of(tested), [&](const Type *p) { return std::ranges::find(parts, p) != parts.end(); });
        if (!any_part) {
            diags_.report(Diagnostic::error("not-a-part", std::format("'{}' isn't a part of '{}'", to_string(*tested), to_string(*value)))
                              .primary(is.type->location)
                              .because("so the answer would always be false"));
        }
        return types_.bool_type();
    }

    const Type *Checker::check_else(const ast::ElseExpr &else_expr, const Type *expected) {
        const bool can_wrap = expected && !is_error(expected) && !is_void(expected);
        const Type *value = check_child(else_expr.value, can_wrap ? types_.optional(expected) : nullptr);
        const bool optional = value->kind == Type::Kind::Union && static_cast<const UnionType *>(value)->index_of(types_.null_type());
        const Type *result = optional ? without(value, types_.null_type()) : value;
        if (!is_error(value) && !optional) {
            diags_.report(Diagnostic::error("never-null", std::format("this is '{}', which is never null, so else has nothing to catch",
                                                                      to_string(*value)))
                              .primary(else_expr.value->span)
                              .related(else_expr.location, "this else"));
        }
        if (needs_drop(value)) note_stored(*else_expr.value); // what it holds comes out of it

        if (else_expr.fallback) {
            const Type *fallback = check_expression(*else_expr.fallback, is_error(result) ? nullptr : result);
            require(*else_expr.fallback, fallback, result, else_expr.value->span);
            if (needs_drop(result)) note_stored(*else_expr.fallback);
        }
        if (else_expr.block) {
            check_block(*else_expr.block);
            if (!always_leaves(*else_expr.block)) {
                diags_.report(Diagnostic::error("else-must-leave", "this block has to leave, with return, break or continue")
                                  .primary(else_expr.location)
                                  .because("when the value is null there's nothing to carry on with")
                                  .suggest("to carry on instead, give a value to use: else 0"));
            }
        }
        return result;
    }
} // namespace eliz::sema
