// Enums, and switch: picking a case by number, rune, string or enum member.
#include "sema/Checker.h"
#include "support/String.h"
#include <algorithm>
#include <format>

namespace eliz::sema {
    namespace {
        // A number as written: 3, -1 or 'a'. Nullopt for anything else, which isn't known until the program runs.
        std::optional<__int128> written_number(const ast::Expr &expr) {
            if (const auto *integer = ast::as<ast::IntegerExpr>(&expr)) {
                const auto value = integer_value(integer->text);
                if (!value) return std::nullopt;
                return static_cast<__int128>(*value);
            }
            if (const auto *rune = ast::as<ast::CharExpr>(&expr)) return static_cast<__int128>(char_value(rune->text));
            if (const auto *unary = ast::as<ast::UnaryExpr>(&expr); unary && unary->op == TokenKind::Minus && unary->operand) {
                const auto value = written_number(*unary->operand);
                if (!value) return std::nullopt;
                return -*value;
            }
            return std::nullopt;
        }

        bool fits(__int128 value, const IntegerType &type) {
            if (type.bits >= 64) return true; // a written number can't go past 64 bits anyway
            const __int128 one = 1;
            const __int128 lowest = type.is_signed ? -(one << (type.bits - 1)) : 0;
            const __int128 highest = type.is_signed ? (one << (type.bits - 1)) - 1 : (one << type.bits) - 1;
            return value >= lowest && value <= highest;
        }

        // " as c", for taking it out
        SourceLocation name_and_as(const ast::SwitchCase &arm) {
            SourceLocation span = arm.as_location;
            if (arm.name_location.line != span.line) return arm.name_location;
            span.column -= 1; // the space before as
            span.length = arm.name_location.column + arm.name_location.length - span.column;
            return span;
        }

        // North, South and West; North, South or West; North, South, West
        std::string join_names(const std::vector<std::string> &names, std::string_view last = " and ") {
            std::string joined;
            for (std::size_t i = 0; i < names.size(); ++i) {
                if (i > 0) joined += i + 1 == names.size() ? last : ", ";
                joined += names[i];
            }
            return joined;
        }
    } // namespace

    // ---- enums ------------------------------------------------------------------------------

    void Checker::resolve_enum_members(const ast::EnumDecl &decl) {
        EnumType &type = *enum_types_.at(&decl);

        const Type *backing = decl.backing ? resolve_type(*decl.backing) : types_.builtin("i32");
        if (!is_error(backing) && backing->kind != Type::Kind::Integer) {
            diags_.report(Diagnostic::error("bad-enum-type", std::format("an enum is kept as an integer, and '{}' isn't one", to_string(*backing)))
                              .primary(decl.backing->location)
                              .suggest("leave it out for i32, or pick an integer type such as @u8"));
        }
        if (is_error(backing) || backing->kind != Type::Kind::Integer) backing = types_.builtin("i32");
        type.backing = static_cast<const IntegerType *>(backing);

        __int128 next = 0; // a member without a value is one more than the member before
        for (const auto &member : decl.members) {
            if (const auto *earlier = type.find(member.name)) {
                diags_.report(Diagnostic::error("duplicate-name", std::format("'{}' already has a member '{}'", decl.name, member.name))
                                  .primary(member.location, "declared again here")
                                  .related(earlier->location, "first declared here"));
                continue;
            }

            __int128 value = next;
            if (member.value) {
                check_expression(*member.value, type.backing); // out-of-range numbers are reported here
                const auto written = written_number(*member.value);
                if (!written) {
                    diags_.report(Diagnostic::error("enum-value", "a member's value has to be a number written out")
                                      .primary(member.value->span)
                                      .because("each member is a fixed number, known before the program runs"));
                } else {
                    value = *written;
                }
            } else if (!fits(value, *type.backing)) {
                diags_.report(Diagnostic::error("enum-overflow", std::format("'{}' would be {}, which doesn't fit in '{}'", member.name,
                                                                             static_cast<long long>(value), to_string(*type.backing)))
                                  .primary(member.location)
                                  .suggest(std::format("give the enum a wider type: enum {} @i64", decl.name)));
            }

            // two members with one number would be the same member, and a switch couldn't tell them apart
            const auto bits = static_cast<std::uint64_t>(value);
            for (const auto &earlier : type.members) {
                if (earlier.value != bits) continue;
                diags_.report(Diagnostic::error("same-value", std::format("'{}' has the same value as '{}'", member.name, earlier.name))
                                  .primary(member.value ? member.value->span : member.location)
                                  .related(earlier.location, std::format("'{}' is {} too", earlier.name, static_cast<long long>(value)))
                                  .because("a switch couldn't tell them apart"));
                break;
            }
            type.members.push_back(EnumType::Member{.name = member.name, .value = bits, .location = member.location});
            next = value + 1;
        }
    }

    void Checker::report_unknown_enum_member(const EnumType &type, std::string_view name, SourceLocation at) {
        auto error = Diagnostic::error("unknown-member", std::format("'{}' has no member '{}'", type.decl.name, name)).primary(at);

        const EnumType::Member *closest = nullptr;
        std::size_t best = max_typo_distance(name) + 1;
        for (const auto &member : type.members) {
            const std::size_t distance = edit_distance(name, member.name);
            if (distance < best) {
                best = distance;
                closest = &member;
            }
        }
        if (closest) {
            error.related(closest->location, std::format("'{}' is declared here", closest->name))
                .suggest(std::format("did you mean '{}'?", closest->name));
        }
        diags_.report(std::move(error));
    }

    // ---- switch -----------------------------------------------------------------------------

    const Type *Checker::check_switch(const ast::SwitchExpr &switch_expr, const Type *expected) {
        if (!switch_expr.subject) return types_.error();
        const Type *subject = check_expression(*switch_expr.subject);
        const bool switchable = subject->kind == Type::Kind::Integer || subject->kind == Type::Kind::Rune ||
                                subject->kind == Type::Kind::Enum || subject->kind == Type::Kind::Union || subject == types_.str();
        if (!is_error(subject) && !switchable) {
            diags_.report(Diagnostic::error("cant-switch", std::format("a switch picks by an integer, rune, str, enum or union, and this is '{}'",
                                                                       to_string(*subject)))
                              .primary(switch_expr.subject->span)
                              .suggest("compare it with if and else if instead"));
            subject = types_.error();
        }

        // switch read_line() { ... }: the line is kept until the switch is done, then dropped
        if (needs_drop(subject) && is_new_value(*switch_expr.subject)) {
            facts_->temporaries.erase(switch_expr.subject.get());
            facts_->owned_subjects.insert(&switch_expr);
        }

        const bool gives_value = !switch_expr.is_statement;
        const Type *result = gives_value ? expected : nullptr;
        std::optional<SourceLocation> result_from;
        std::vector<Covered> covered;
        const ast::SwitchCase *else_case = nullptr;

        // switch shape { case Circle { shape.radius } }: inside a case, the subject is the part it names
        const auto *union_subject = subject->kind == Type::Kind::Union ? static_cast<const UnionType *>(subject) : nullptr;
        const Symbol *narrowed = union_subject ? narrowable(*switch_expr.subject) : nullptr;

        const LateStates late_before = late_;
        std::vector<LateStates> late_ways;
        for (const auto &arm : switch_expr.cases) {
            late_ = late_before;
            if (else_case) {
                diags_.report(Diagnostic::error("after-else", "nothing can come after else")
                                  .primary(arm.location)
                                  .related(else_case->location, "the else")
                                  .because("else takes everything the cases before it don't, so this could never run"));
            } else if (arm.is_else()) {
                else_case = &arm;
            }
            const std::size_t covered_before = covered.size();
            for (const auto &pattern : arm.patterns) check_case_pattern(pattern, subject, covered);

            // case Circle as c: c is what matched, whether or not the subject has a name to narrow
            Scope case_scope(scope_);
            Scope *outer = scope_;
            scope_ = &case_scope;
            if (!arm.name.empty()) {
                const Type *named = types_.error();
                if (!union_subject) {
                    if (!is_error(subject))
                        diags_.report(Diagnostic::error("case-name", "only a case on a union's parts can name what it matched")
                                          .primary(arm.name_location)
                                          .because(std::format("here it's always '{}', which the subject already is", to_string(*subject)))
                                          .fix("leave the name out", {Edit{name_and_as(arm), ""}}));
                } else {
                    std::vector<const Type *> parts;
                    for (std::size_t i = covered_before; i < covered.size(); ++i)
                        parts.push_back(union_subject->parts[static_cast<std::size_t>(covered[i].from)]);
                    if (!parts.empty()) named = subset(union_subject, parts);
                }
                facts_->case_names[&arm] = named;
                declare_local(Symbol{.kind = Symbol::Kind::Variable,
                                     .name = arm.name,
                                     .location = arm.name_location,
                                     .type = named,
                                     .is_const = true,
                                     .is_case_name = true});
            }

            const auto saved = narrowed_;
            if (narrowed) {
                std::vector<const Type *> parts;
                if (arm.is_else()) {
                    for (std::size_t i = 0; i < union_subject->parts.size(); ++i) {
                        const auto index = static_cast<__int128>(i);
                        if (std::ranges::none_of(covered, [&](const Covered &c) { return c.from == index; }))
                            parts.push_back(union_subject->parts[i]);
                    }
                } else {
                    for (std::size_t i = covered_before; i < covered.size(); ++i)
                        parts.push_back(union_subject->parts[static_cast<std::size_t>(covered[i].from)]);
                }
                if (!parts.empty()) narrowed_[narrowed] = subset(union_subject, parts);
            }
            check_case_result(arm, gives_value, result, result_from);
            narrowed_ = saved;
            scope_ = outer;
            if (!arm.body || !always_leaves(*arm.body)) late_ways.push_back(late_);
        }

        // with nothing matched, no case runs; an enum or union switch always matches one
        const bool covers_all = else_case || subject->kind == Type::Kind::Enum || subject->kind == Type::Kind::Union;
        if (!covers_all || late_ways.empty()) late_ways.push_back(late_before);
        merge_late(late_before, late_ways);

        if (subject->kind == Type::Kind::Enum && !else_case) {
            report_missing_cases(switch_expr, static_cast<const EnumType &>(*subject), covered);
        } else if (union_subject && !else_case) {
            report_missing_parts(switch_expr, *union_subject, covered);
        } else if (gives_value && !else_case && !is_error(subject)) {
            diags_.report(Diagnostic::error("missing-else", "a switch that gives a value needs an else")
                              .primary(switch_expr.closing_brace)
                              .because("a value has to come out even when no case matches")
                              .suggest("add else = and the value for everything else"));
        }

        if (!gives_value) return types_.void_type();
        return result ? result : types_.void_type();
    }

    void Checker::check_case_pattern(const ast::CasePattern &pattern, const Type *subject, std::vector<Covered> &covered) {
        if (!pattern.value || is_error(subject)) return;

        std::optional<Covered> found;
        if (subject->kind == Type::Kind::Union) {
            found = check_part_case(pattern, static_cast<const UnionType &>(*subject));
        } else if (subject->kind == Type::Kind::Enum) {
            found = check_enum_case(pattern, static_cast<const EnumType &>(*subject));
        } else if (subject == types_.str()) {
            const Type *type = check_expression(*pattern.value, subject);
            require(*pattern.value, type, subject);
            const auto *text = ast::as<ast::StringExpr>(pattern.value.get());
            if (pattern.range_end) {
                diags_.report(Diagnostic::error("text-range", "strings can't make a range").primary(pattern.value->span));
            } else if (!text) {
                diags_.report(Diagnostic::error("case-not-written", "a case has to be a string written out, like \"build\"")
                                  .primary(pattern.value->span)
                                  .suggest("compare it with if instead"));
            } else {
                found = Covered{.text = string_value(text->text), .location = pattern.value->span};
            }
        } else {
            found = check_number_case(pattern, subject);
        }
        if (!found) return;

        const auto overlaps = [](const Covered &a, const Covered &b) {
            if (a.text || b.text) return a.text == b.text;
            return a.from <= b.to && b.from <= a.to;
        };
        for (const auto &earlier : covered) {
            if (!overlaps(earlier, *found)) continue;
            diags_.report(Diagnostic::error("duplicate-case", "this is already handled by an earlier case")
                              .primary(found->location)
                              .related(earlier.location, "handled here")
                              .because("the first case that matches runs, so this one never would"));
            return;
        }
        covered.push_back(*found);
    }

    // case North: a member of the enum being switched on, by its name alone, or written in full
    std::optional<Checker::Covered> Checker::check_enum_case(const ast::CasePattern &pattern, const EnumType &type) {
        const ast::Expr &value = *pattern.value;
        if (pattern.range_end) {
            diags_.report(Diagnostic::error("enum-range", "enum members can't make a range")
                              .primary(value.span)
                              .suggest("list them instead: case A, B, C"));
            return std::nullopt;
        }

        const EnumType::Member *member = nullptr;
        const auto *name = ast::as<ast::NameExpr>(&value);
        if (name && name->path.size() == 1) {
            member = type.find(name->path[0]);
            if (!member) {
                report_unknown_enum_member(type, name->path[0], name->location);
                return std::nullopt;
            }
            facts_->enum_values[&value] = member->value;
            facts_->expression_types[&value] = &type;
        } else {
            // Direction::North written in full
            const Type *found = check_expression(value, &type);
            if (found != &type) {
                require(value, found, &type);
                return std::nullopt;
            }
            const auto known = facts_->enum_values.find(&value);
            if (known == facts_->enum_values.end()) {
                diags_.report(Diagnostic::error("case-not-written", std::format("a case has to name a member of '{}'", type.decl.name))
                                  .primary(value.span));
                return std::nullopt;
            }
            for (const auto &candidate : type.members)
                if (candidate.value == known->second) member = &candidate;
        }
        const auto number = static_cast<__int128>(member->value);
        return Covered{.from = number, .to = number, .location = value.span};
    }

    // case Circle, case null: one of the union's parts, by its type
    std::optional<Checker::Covered> Checker::check_part_case(const ast::CasePattern &pattern, const UnionType &type) {
        const ast::Expr &value = *pattern.value;
        const Type *part = nullptr;
        if (value.kind == ast::Expr::Kind::Null) {
            part = types_.null_type();
        } else if (const auto *name = ast::as<ast::NameExpr>(&value); name && name->generic_args.empty()) {
            ast::NamedType named(name->location);
            named.path = name->path;
            part = resolve_named_type(named);
            if (is_error(part)) return std::nullopt;
        }

        if (!part || pattern.range_end) {
            diags_.report(Diagnostic::error("case-not-a-type", std::format("a case on '{}' names one of its types", to_string(type)))
                              .primary(pattern.range_end ? pattern.range_end->span : value.span)
                              .suggest(std::format("write the type, like case {}", to_string(*type.parts.front()))));
            return std::nullopt;
        }
        const auto index = type.index_of(part);
        if (!index) {
            std::vector<std::string> names;
            for (const Type *candidate : type.parts) names.push_back(to_string(*candidate));
            diags_.report(Diagnostic::error("not-a-part", std::format("'{}' isn't one of the types in '{}'", to_string(*part), to_string(type)))
                              .primary(value.span)
                              .because(std::format("it can only be {}", join_names(names, " or "))));
            return std::nullopt;
        }
        facts_->expression_types[&value] = part;
        const auto number = static_cast<__int128>(*index);
        return Covered{.from = number, .to = number, .location = value.span};
    }

    // case 3, case -1, case 'a', case 1..=5
    std::optional<Checker::Covered> Checker::check_number_case(const ast::CasePattern &pattern, const Type *subject) {
        const auto number_of = [&](const ast::Expr &expr) -> std::optional<__int128> {
            const Type *type = check_expression(expr, subject);
            require(expr, type, subject);
            const auto number = written_number(expr);
            if (!number) {
                diags_.report(Diagnostic::error("case-not-written", "a case has to be a number written out, like 3 or 'a'")
                                  .primary(expr.span)
                                  .because("each case is known before the program runs, so two can never match the same value")
                                  .suggest("compare it with if instead"));
            }
            return number;
        };

        const auto from = number_of(*pattern.value);
        if (!pattern.range_end) {
            if (!from) return std::nullopt;
            return Covered{.from = *from, .to = *from, .location = pattern.value->span};
        }

        const auto end = number_of(*pattern.range_end);
        if (!from || !end) return std::nullopt;
        const __int128 to = pattern.inclusive ? *end : *end - 1;
        SourceLocation span = pattern.value->span;
        if (pattern.range_end->span.line == span.line)
            span.length = pattern.range_end->span.column + pattern.range_end->span.length - span.column;
        if (to < *from) {
            auto error = Diagnostic::error("empty-case-range", "this range has nothing in it").primary(span);
            if (*end < *from) error.because("it ends before it starts");
            else error.because("the end isn't included").suggest("write ..= to include it");
            diags_.report(std::move(error));
            return std::nullopt;
        }
        return Covered{.from = *from, .to = to, .location = span};
    }

    // What a case does: case X = value, or case X { ... }
    void Checker::check_case_result(const ast::SwitchCase &arm, bool gives_value, const Type *&result,
                                    std::optional<SourceLocation> &result_from) {
        if (arm.body) {
            check_block(*arm.body);
            if (gives_value && !always_leaves(*arm.body)) {
                diags_.report(Diagnostic::error("case-needs-value", "this case gives no value")
                                  .primary(arm.location)
                                  .because("the switch is used as a value, so every case has to give one")
                                  .suggest("give it with = value, or end the block with return or break"));
            }
            return;
        }
        if (!arm.value) return;

        if (!gives_value) {
            check_expression(*arm.value); // case A = println("a"): run for what it does
            return;
        }
        const Type *type = check_expression(*arm.value, result);
        if (is_error(type)) return;
        if (!result) {
            if (is_void(type)) {
                diags_.report(Diagnostic::error("no-value", "this gives no value").primary(arm.value->span));
                return;
            }
            result = type;
            result_from = arm.value->span;
        } else {
            require(*arm.value, type, result, result_from);
        }
        if (needs_drop(result)) note_stored(*arm.value); // kept in the switch's value
    }

    void Checker::report_missing_cases(const ast::SwitchExpr &switch_expr, const EnumType &type, const std::vector<Covered> &covered) {
        std::vector<std::string> missing;
        for (const auto &member : type.members) {
            const auto number = static_cast<__int128>(member.value);
            const bool handled = std::ranges::any_of(covered, [&](const Covered &c) { return c.from <= number && number <= c.to; });
            if (!handled) missing.emplace_back(member.name);
        }
        if (missing.empty()) return;

        const std::string names = join_names(missing);
        diags_.report(Diagnostic::error("missing-case", std::format("this switch doesn't handle {}", names))
                          .primary(switch_expr.subject->span, std::format("a '{}'", type.decl.name))
                          .because("a switch on an enum handles every member, so adding one shows each switch to update")
                          .suggest(std::format("add case {}, or an else", join_names(missing, ", "))));
    }

    void Checker::report_missing_parts(const ast::SwitchExpr &switch_expr, const UnionType &type, const std::vector<Covered> &covered) {
        std::vector<std::string> missing;
        for (std::size_t i = 0; i < type.parts.size(); ++i) {
            const auto index = static_cast<__int128>(i);
            if (std::ranges::none_of(covered, [&](const Covered &c) { return c.from == index; })) missing.push_back(to_string(*type.parts[i]));
        }
        if (missing.empty()) return;

        const std::string names = join_names(missing);
        diags_.report(Diagnostic::error("missing-case", std::format("this switch doesn't handle {}", names))
                          .primary(switch_expr.subject->span, std::format("this is '{}'", to_string(type)))
                          .because("a switch on a union handles every type it can be")
                          .suggest(std::format("add case {}, or an else", join_names(missing, ", "))));
    }
} // namespace eliz::sema
