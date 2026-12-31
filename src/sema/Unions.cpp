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
                    // p.name = ... counts for p, whose fields' narrowing goes with it
                    const ast::Expr *target = assign.target.get();
                    while (const auto *member = ast::as<ast::MemberExpr>(target)) target = member->object.get();
                    const auto *name = ast::as<ast::NameExpr>(target);
                    const bool sets = assign.op == TokenKind::Eq || target != assign.target.get();
                    if (sets && name && name->path.size() == 1) names.insert(name->path[0]);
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
        return kind == ast::Stmt::Kind::Return || kind == ast::Stmt::Kind::Fail || kind == ast::Stmt::Kind::Break ||
               kind == ast::Stmt::Kind::Continue;
    }

    const Type *Checker::narrowed_type(const ast::NameExpr &name, const Instance *in) const {
        const auto &reads = facts_for(in).narrowed_reads;
        const auto found = reads.find(&name);
        return found != reads.end() ? found->second : nullptr;
    }

    // ---- what conditions say ----------------------------------------------------------------

    const Type *Checker::narrowed_field(const ast::MemberExpr &member, const Instance *in) const {
        const auto &fields = facts_for(in).narrowed_fields;
        const auto found = fields.find(&member);
        return found != fields.end() ? found->second : nullptr;
    }

    // p.name or p.inner.name, where p is a local or parameter holding the struct itself (not a
    // pointer to it, which other code could change): a place that can be narrowed. Null otherwise.
    const Symbol *Checker::field_place(const ast::MemberExpr &member) const {
        std::vector<std::string_view> path;
        const ast::Expr *at = &member;
        const Type *field_type = nullptr;
        while (const auto *part = ast::as<ast::MemberExpr>(at)) {
            if (!part->object) return nullptr;
            const Type *owner = checked_type(*part->object);
            const Type *type = nullptr;
            if (owner->kind == Type::Kind::Struct) {
                for (const auto &field : static_cast<const StructType *>(owner)->fields)
                    if (field.name == part->member) type = field.type;
            } else if (owner->kind == Type::Kind::Tuple) {
                const auto position = ast::tuple_position(*part);
                const auto &elements = static_cast<const TupleType *>(owner)->elements;
                if (position && *position < elements.size()) type = elements[*position];
            }
            if (!type) return nullptr; // a pointer, .len, or a method
            if (!field_type) field_type = type;
            path.push_back(part->member);
            at = part->object.get();
        }
        const auto *name = ast::as<ast::NameExpr>(at);
        if (!name || name->path.size() != 1) return nullptr;
        bool outside_lambda = false;
        const Symbol *root = scope_->find(name->path[0], &outside_lambda);
        if (!root || outside_lambda || (root->kind != Symbol::Kind::Variable && root->kind != Symbol::Kind::Parameter)) return nullptr;

        std::string key;
        for (auto part = path.rbegin(); part != path.rend(); ++part) key += (key.empty() ? "" : ".") + std::string(*part);
        if (const auto known = field_place_keys_.find({root, key}); known != field_place_keys_.end()) return &known->second->symbol;
        // named as its variable is, so a loop that assigns the variable forgets it too
        FieldPlace &place = field_places_.emplace_back(FieldPlace{
            .symbol = Symbol{.kind = Symbol::Kind::Variable, .name = root->name, .location = root->location, .type = field_type},
            .root = root,
            .path = key});
        field_place_keys_[{root, key}] = &place;
        field_place_of_[&place.symbol] = &place;
        return &place.symbol;
    }

    void Checker::forget_fields(const ast::Expr &place) {
        const Symbol *root = nullptr;
        std::string prefix;
        if (const auto *name = ast::as<ast::NameExpr>(&place); name && name->path.size() == 1) {
            root = scope_->find(name->path[0]);
        } else if (const auto *member = ast::as<ast::MemberExpr>(&place)) {
            const Symbol *symbol = field_place(*member);
            if (!symbol) return;
            const FieldPlace &field = *field_place_of_.at(symbol);
            root = field.root;
            prefix = field.path;
        }
        if (!root) return;
        std::erase_if(narrowed_, [&](const auto &entry) {
            const auto field = field_place_of_.find(entry.first);
            if (field == field_place_of_.end() || field->second->root != root) return false;
            const std::string &path = field->second->path;
            return prefix.empty() || path == prefix || path.starts_with(prefix + ".");
        });
    }

    const Symbol *Checker::narrowable(const ast::Expr &expr) const {
        if (const auto *member = ast::as<ast::MemberExpr>(&expr)) {
            const Symbol *field = field_place(*member);
            return field && current_type(*field)->kind == Type::Kind::Union ? field : nullptr;
        }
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
        return kept.empty() ? type : subset(type, kept); // nothing left: the code there can't run anyway
    }

    const Type *Checker::common_parts(const Type *type, const Type *kept) {
        const auto wanted = parts_of(kept);
        std::vector<const Type *> common;
        for (const Type *part : parts_of(type))
            if (std::ranges::find(wanted, part) != wanted.end()) common.push_back(part);
        return common.empty() ? type : subset(type, common);
    }

    // some of a union's parts, with those that were errors still errors
    const Type *Checker::subset(const Type *whole, const std::vector<const Type *> &parts) {
        std::vector<const Type *> errors;
        for (const Type *error : errors_of(whole))
            if (std::ranges::find(parts, error) != parts.end()) errors.push_back(error);
        return types_.union_of(parts, errors);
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

    // x else 0, x else { return }, x else as e { ... }: what x holds, unless it's null or an error
    const Type *Checker::check_else(const ast::ElseExpr &else_expr, const Type *expected) {
        const bool can_wrap = expected && !is_error(expected) && !is_void(expected);
        const Type *value = check_child(else_expr.value, can_wrap ? types_.optional(expected) : nullptr);

        std::vector<const Type *> caught;
        const auto errors = errors_of(value);
        for (const Type *part : parts_of(value))
            if (part == types_.null_type() || std::ranges::find(errors, part) != errors.end()) caught.push_back(part);
        const bool catches_errors = !errors.empty();
        const Type *result = value;
        if (!is_error(value) && caught.empty()) {
            diags_.report(Diagnostic::error("never-null", std::format("this is '{}', which can't be null or an error, so else has nothing to catch",
                                                                      to_string(*value)))
                              .primary(else_expr.value->span)
                              .related(else_expr.location, "this else"));
        } else if (!caught.empty()) {
            const Type *caught_type = subset(value, caught);
            facts_->caught[&else_expr] = caught_type;
            result = without(value, caught_type);
        }
        if (needs_drop(value)) note_stored(*else_expr.value); // what it holds comes out of it

        if (else_expr.fallback) {
            const Type *fallback = check_expression(*else_expr.fallback, is_error(result) ? nullptr : result);
            require(*else_expr.fallback, fallback, result, else_expr.value->span);
            if (needs_drop(result)) note_stored(*else_expr.fallback);
        }
        if (else_expr.block) {
            Scope caught_scope(scope_);
            Scope *outer = scope_;
            scope_ = &caught_scope;
            if (!else_expr.name.empty()) {
                const Type *named = caught.empty() ? types_.error() : subset(value, caught);
                facts_->else_names[&else_expr] = named;
                declare_local(Symbol{.kind = Symbol::Kind::Variable, .name = else_expr.name, .location = else_expr.name_location,
                                     .type = named, .is_const = true});
            }
            const LateStates late_before = late_;
            check_block(*else_expr.block);
            scope_ = outer;
            if (always_leaves(*else_expr.block)) late_ = late_before; // only the other way carries on
            else maybe_ran(late_before);
            // save() else { println("not saved") } can carry on: there's no value to be missing
            if (!is_void(result) && !always_leaves(*else_expr.block)) {
                diags_.report(Diagnostic::error("else-must-leave", "this block has to leave, with return, fail, break or continue")
                                  .primary(else_expr.location)
                                  .because(catches_errors ? "when it fails there's no value to carry on with"
                                                          : "when the value is null there's nothing to carry on with")
                                  .suggest("to carry on instead, give a value to use: else 0"));
            }
        }
        return result;
    }

    // try parse(text): the value, or the error handed straight up to whoever called this function
    const Type *Checker::check_try(const ast::TryExpr &attempt) {
        const Type *value = check_child(attempt.value, nullptr);
        if (is_error(value)) return value;

        const auto errors = errors_of(value);
        if (errors.empty()) {
            SourceLocation keyword = attempt.location;
            keyword.length = 4; // and the space after it
            diags_.report(Diagnostic::error("nothing-to-try", std::format("this is '{}', which never fails, so there's nothing to try",
                                                                          to_string(*value)))
                              .primary(attempt.value->span)
                              .fix("remove the try", {Edit{keyword, ""}}));
            return value;
        }
        if (needs_drop(value)) note_stored(*attempt.value);

        const auto passed_on = body_.result ? errors_of(body_.result) : std::vector<const Type *>{};
        std::vector<std::string> missing;
        for (const Type *error : errors)
            if (std::ranges::find(passed_on, error) == passed_on.end()) missing.push_back(to_string(*error));
        if (passed_on.empty()) {
            diags_.report(Diagnostic::error("try-outside", "try hands the error to the caller, but this function doesn't fail")
                              .primary(attempt.location)
                              .because(std::format("this can fail with {}", to_string(*types_.union_of(errors))))
                              .suggest(std::format("catch it here with else, or add fails {} to the function", to_string(*types_.union_of(errors)))));
        } else if (!missing.empty()) {
            std::string list;
            for (std::size_t i = 0; i < missing.size(); ++i) list += (i > 0 ? i + 1 == missing.size() ? " and " : ", " : "") + missing[i];
            diags_.report(Diagnostic::error("try-mismatch", std::format("this can fail with {}, which this function can't", list))
                              .primary(attempt.value->span)
                              .because(std::format("it only fails with {}", to_string(*types_.union_of(passed_on))))
                              .suggest(std::format("add {} to its fails, or catch it here with else", list)));
        }
        return without(value, types_.union_of(errors));
    }

    // fail @ParseError { at: 3 }
    void Checker::check_fail(const ast::FailStmt &stmt) {
        if (!stmt.error) return;
        const auto errors = body_.result ? errors_of(body_.result) : std::vector<const Type *>{};
        if (errors.empty()) {
            const Type *error = check_expression(*stmt.error);
            auto report = Diagnostic::error("fail-outside", "this function doesn't fail, so it can't fail here").primary(stmt.location);
            if (!is_error(error)) report.suggest(std::format("add fails {} after its result type", to_string(*error)));
            diags_.report(std::move(report));
            return;
        }
        const Type *wanted = types_.union_of(errors);
        const Type *error = check_expression(*stmt.error, wanted);
        require(*stmt.error, error, wanted);
        if (needs_drop(error)) note_stored(*stmt.error);
    }

    // @i32 fails ParseError, or fails IoError alone on a function that gives nothing else
    const Type *Checker::resolve_fails(const ast::FailsType &type) {
        const Type *value = type.value ? resolve_type(*type.value) : types_.void_type();
        const Type *error = resolve_type(*type.error);
        if (is_error(value) || is_error(error)) return types_.error();

        const auto values = parts_of(value);
        for (const Type *part : parts_of(error)) {
            if (part == types_.null_type() || is_void(part)) {
                diags_.report(Diagnostic::error("bad-error", std::format("'{}' can't be an error", to_string(*part)))
                                  .primary(type.error->location)
                                  .because("an error has to say what went wrong")
                                  .suggest(part == types_.null_type() ? "for a value that may be missing, use ?T instead" : "make a struct for it"));
                return types_.error();
            }
            if (std::ranges::find(values, part) != values.end()) {
                diags_.report(Diagnostic::error("bad-error", std::format("'{}' is both the value and an error", to_string(*part)))
                                  .primary(type.error->location)
                                  .because("they couldn't be told apart")
                                  .suggest("make a struct for the error, such as struct BadInput { why @str }"));
                return types_.error();
            }
        }
        return types_.failing(value, error);
    }

    void Checker::report_ignored_error(const ast::Expr &expr, const Type *type) {
        const std::string errors = to_string(*types_.union_of(errors_of(type)));
        diags_.report(Diagnostic::error("ignored-error", std::format("this can fail with {}, and nothing handles it", errors))
                          .primary(expr.span)
                          .suggest("pass it on with try, or catch it with else { ... }"));
    }

    bool Checker::gives_nothing(const Type *type) {
        if (is_void(type)) return true;
        if (type->kind != Type::Kind::Union) return false;
        const auto &whole = static_cast<const UnionType &>(*type);
        return std::ranges::all_of(whole.parts, [&](const Type *part) { return is_void(part) || whole.is_error_part(part); });
    }
} // namespace eliz::sema
