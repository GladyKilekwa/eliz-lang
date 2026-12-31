#include "sema/Checker.h"
#include "support/String.h"
#include <algorithm>
#include <cctype>

#include <array>
#include <format>

namespace eliz::sema {
    void Checker::check(std::span<const SourceUnit> units) {
        // The prelude first: the scope of every file that uses it sits inside its pub names.
        for (const auto &unit : units) {
            if (!unit.is_prelude) continue;
            const FileState &prelude = add_file(unit, nullptr);
            for (const auto &decl : unit.ast->decls) {
                if (!decl || !decl->is_pub) continue;
                if (const Symbol *symbol = prelude.scope.find_here(decl->name)) prelude_scope_.declare(*symbol);
            }
        }
        for (const auto &unit : units)
            if (!unit.is_prelude) add_file(unit, uses_prelude(unit) ? &prelude_scope_ : nullptr);

        for (auto &file : files_) bind_imports(file);
        for (const auto &file : files_) warn_about_naming(*file.unit->ast);

        // In passes, so nothing depends on the order of the files or of what's in them: a
        // function can call one declared further down, and a struct can hold a struct declared
        // in another file.
        const auto in_every_file = [&](const auto &pass) {
            for (auto &file : files_) {
                const InFile in_file(*this, file);
                for (const auto &decl : file.unit->ast->decls)
                    if (decl) pass(*decl);
            }
        };

        in_every_file([&](const ast::Decl &decl) {
            if (const auto *structure = ast::as<ast::StructDecl>(&decl)) resolve_struct_fields(*structure);
            if (const auto *enumeration = ast::as<ast::EnumDecl>(&decl)) resolve_enum_members(*enumeration);
        });

        in_every_file([&](const ast::Decl &decl) {
            if (const auto *alias = ast::as<ast::AliasDecl>(&decl); alias && alias->type) alias_type(*alias);
        });

        in_every_file([&](const ast::Decl &decl) {
            if (const auto *function = ast::as<ast::FunctionDecl>(&decl)) resolve_signature(*function, nullptr);

            if (const auto *extend = ast::as<ast::ExtendDecl>(&decl)) declare_extend(*extend);

            if (const auto *interface = ast::as<ast::InterfaceDecl>(&decl)) {
                for (const auto &function : interface->functions)
                    if (function) resolve_signature(*function, types_.error()); // self's type depends on who implements it
            }
        });

        // after every signature, so an interface's and its implementations' can be compared
        in_every_file([&](const ast::Decl &decl) {
            const auto *extend = ast::as<ast::ExtendDecl>(&decl);
            if (extend && extend->interface && extend->type) check_implements(*extend, written_type(*extend->type));
        });

        in_every_file([&](const ast::Decl &decl) {
            if (const auto *structure = ast::as<ast::StructDecl>(&decl)) check_contains_itself(*structure);
        });

        in_every_file([&](const ast::Decl &decl) {
            if (const auto *global = ast::as<ast::VarDecl>(&decl)) global_type(*global);
            if (const auto *alias = ast::as<ast::AliasDecl>(&decl); alias && alias->target) alias_value(*alias);
        });

        in_every_file([&](const ast::Decl &decl) {
            if (const auto *structure = ast::as<ast::StructDecl>(&decl)) check_field_defaults(*structure);
        });

        in_every_file([&](const ast::Decl &decl) {
            if (const auto *function = ast::as<ast::FunctionDecl>(&decl)) check_function(*function);

            if (const auto *extend = ast::as<ast::ExtendDecl>(&decl))
                for (const auto &function : extend->functions)
                    if (function) check_function(*function);
        });

        instantiate_drops();
    }

    // ---- files and modules ------------------------------------------------------------------

    Checker::InFile::InFile(Checker &checker, FileState &file)
        : checker_(checker), outer_file_(checker.file_), outer_scope_(checker.scope_) {
        checker.file_ = &file;
        checker.scope_ = &file.scope;
    }

    Checker::InFile::~InFile() {
        checker_.file_ = outer_file_;
        checker_.scope_ = outer_scope_;
    }

    Checker::FileState &Checker::add_file(const SourceUnit &unit, const Scope *parent) {
        FileState &file = files_.emplace_back(FileState{.unit = &unit, .scope = Scope(parent)});
        file_states_[unit.ast] = &file;

        const InFile in_file(*this, file);
        declare_top_level(*unit.ast);
        return file;
    }

    // every file but the prelude itself, unless it says #(no_prelude) before its module line
    bool Checker::uses_prelude(const SourceUnit &unit) const {
        if (unit.is_prelude) return false;
        for (const auto &attribute : unit.ast->attributes)
            if (attribute.name == "no_prelude") return false;
        return true;
    }

    void Checker::bind_imports(FileState &file) {
        const auto &imports = file.unit->ast->imports;
        for (std::size_t i = 0; i < imports.size(); ++i) {
            const ast::Import &import = imports[i];
            const ast::File *target = i < file.unit->imports.size() ? file.unit->imports[i] : nullptr;
            const auto state = target ? file_states_.find(target) : file_states_.end();

            // not found, or it had errors of its own: both already reported
            if (state == file_states_.end()) {
                file.has_failed_import = true;
                if (!import.alias.empty()) file.imports[import.alias].failed = true;
                continue;
            }

            // import "./shapes" as geo: written geo:: here, whatever the module calls itself
            const std::string_view name = import.alias.empty() ? target->module_name : import.alias;
            auto &module = file.imports[name];
            if (std::ranges::find(module.files, state->second) == module.files.end()) module.files.push_back(state->second);
        }
    }

    // modules are snake_case and types PascalCase, so io::println and Point::origin can be told apart
    void Checker::warn_about_naming(const ast::File &file) {
        if (!file.module_name.empty() && !is_snake_case(file.module_name)) {
            const std::string better = to_snake_case(file.module_name);
            diags_.report(Diagnostic::warning("naming", "module names are snake_case")
                              .primary(file.module_location, std::format("this would be '{}'", better))
                              .because("then a module, as in io::println, never looks like a type, as in Point::origin")
                              .suggest(std::format("rename it, and write {}:: where it's used", better),
                                       {{file.module_location, better}}));
        }

        for (const auto &decl : file.decls) {
            const bool is_type = decl && (decl->kind == ast::Decl::Kind::Struct || decl->kind == ast::Decl::Kind::Enum ||
                                          decl->kind == ast::Decl::Kind::Interface);
            if (!is_type || is_pascal_case(decl->name)) continue;

            const std::string better = to_pascal_case(decl->name);
            diags_.report(Diagnostic::warning("naming", "type names are PascalCase")
                              .primary(decl->name_location, std::format("this would be '{}'", better))
                              .suggest("rename it, and where it's used", {{decl->name_location, better}}));
        }
    }

    Checker::FileState &Checker::owner_of(const ast::Decl &decl) {
        const auto found = owners_.find(&decl);
        return found != owners_.end() ? *found->second : *file_;
    }

    bool Checker::is_in_this_file(const ast::Decl &decl) {
        return &owner_of(decl) == file_;
    }

    // geometry.elz:12, for messages about a declaration in another file
    std::string Checker::where_declared(const ast::Decl &decl) {
        return std::format("{}:{}", decl.name_location.file, decl.name_location.line);
    }

    Checker::ModuleMember Checker::find_in_module(std::string_view module, std::string_view member, SourceLocation at) {
        const auto found = file_->imports.find(module);
        if (found == file_->imports.end()) return {.is_module = false};
        const ImportedModule &imported = found->second;
        if (imported.failed) return {.is_module = true}; // its file couldn't be loaded

        // the module's files each have their own names; together they make the module
        const Symbol *match = nullptr;
        const Symbol *hidden = nullptr; // one that's there, but not pub
        for (const FileState *file : imported.files) {
            const Symbol *symbol = file->scope.find_here(member);
            if (!symbol) continue;
            if (!symbol->decl || !symbol->decl->is_pub) {
                hidden = symbol;
                continue;
            }
            if (match) {
                diags_.report(Diagnostic::error("ambiguous-name", std::format("'{}::{}' could mean two things", module, member))
                                  .primary(at)
                                  .because(std::format("both {} and {} declare a pub '{}' in module {}",
                                                       where_declared(*match->decl), where_declared(*symbol->decl), member,
                                                       module)));
                return {.is_module = true};
            }
            match = symbol;
        }
        if (match) return {.is_module = true, .symbol = match};

        if (hidden) {
            diags_.report(Diagnostic::error("private-name", std::format("'{}' isn't pub, so only its own file can use it", member))
                              .primary(at)
                              .because(std::format("it's declared without pub at {}", where_declared(*hidden->decl)))
                              .suggest(std::format("if other files should use it, write pub in front of its declaration")));
            return {.is_module = true};
        }

        auto unknown = Diagnostic::error("unknown-name", std::format("'{}' has no pub '{}'", module, member)).primary(at);
        const auto is_pub = [](const Symbol &symbol) { return symbol.decl && symbol.decl->is_pub; };
        for (const FileState *file : imported.files) {
            if (const Symbol *close = file->scope.closest_here(member, is_pub)) {
                if (at.length > 0)
                    unknown.suggest(std::format("did you mean '{}'?", close->name),
                                    {{at, std::format("{}::{}", module, close->name)}});
                break;
            }
        }
        diags_.report(std::move(unknown));
        return {.is_module = true};
    }

    void Checker::report_unknown_module(std::string_view module, SourceLocation at) {
        if (file_->has_failed_import) return; // most likely the import that wasn't found

        auto error = Diagnostic::error("unknown-module", std::format("'{}' isn't a type or an imported module", module))
                         .primary(at);

        // a misspelt import or type: the closest of either
        std::string_view closest;
        std::size_t best = max_typo_distance(module) + 1;
        for (const auto &[name, imported] : file_->imports) {
            // IO for io is the likeliest mistake of all, so a difference only in case comes first
            const bool same_but_case = to_lower(module) == to_lower(name);
            const std::size_t distance = same_but_case ? 0 : edit_distance(module, name);
            if (distance < best) {
                best = distance;
                closest = name;
            }
        }
        const auto is_type = [](const Symbol &symbol) {
            return symbol.kind == Symbol::Kind::Struct || symbol.kind == Symbol::Kind::Enum || symbol.kind == Symbol::Kind::Alias;
        };
        if (const Symbol *type = scope_->closest(module, is_type);
            type && edit_distance(module, type->name) < best)
            closest = type->name;

        if (!closest.empty()) {
            error.suggest(std::format("did you mean '{}'?", closest), {{at, std::string(closest)}});
        } else {
            error.suggest(std::format("import it at the top of the file, as in import \"./{}\" or import \"esl/{}\"",
                                      module, module));
        }
        diags_.report(std::move(error));
    }

    // ---- names ------------------------------------------------------------------------------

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
                case ast::Decl::Kind::Enum: kind = Symbol::Kind::Enum; break;
                case ast::Decl::Kind::Interface: kind = Symbol::Kind::Interface; break;
                case ast::Decl::Kind::Alias: kind = Symbol::Kind::Alias; break;
                case ast::Decl::Kind::Var: kind = Symbol::Kind::Global; break;
                case ast::Decl::Kind::Extend: kind = Symbol::Kind::Function; break; // skipped below
            }
            owners_[decl.get()] = file_;
            if (const auto *extend = ast::as<ast::ExtendDecl>(decl.get()))
                for (const auto &function : extend->functions)
                    if (function) owners_[function.get()] = file_; // methods, for privacy
            if (decl->kind == ast::Decl::Kind::Extend) continue; // adds methods to a type; declares no name

            const auto *global = ast::as<ast::VarDecl>(decl.get());
            const bool is_const = global && global->variable.is_const;
            declare(*scope_, Symbol{.kind = kind,
                                    .name = decl->name,
                                    .location = decl->name_location,
                                    .decl = decl.get(),
                                    .is_const = is_const});

            // a struct's type exists from the start, so fields anywhere in the file can name it
            if (const auto *structure = ast::as<ast::StructDecl>(decl.get()))
                struct_types_[structure] = types_.new_struct(*structure);
            if (const auto *enumeration = ast::as<ast::EnumDecl>(decl.get()))
                enum_types_[enumeration] = types_.new_enum(*enumeration);
        }
    }

    void Checker::declare_generic_params(Scope &scope, const std::vector<ast::GenericParam> &params,
                                         const std::vector<const Type *> *bound_to, std::size_t first) {
        for (std::size_t i = 0; i < params.size(); ++i) {
            const auto &param = params[i];
            const Type *type = bound_to ? (*bound_to)[first + i] : types_.type_parameter(param, first + i);
            declare(scope, Symbol{.kind = Symbol::Kind::TypeParameter, .name = param.name, .location = param.location, .type = type});
            if (bound_to) continue; // its bounds were already found, with the signature

            auto &bounds = bounds_[&param];
            bounds.clear();
            for (const auto &constraint : param.constraints)
                if (constraint)
                    if (const ast::InterfaceDecl *interface = interface_named(*constraint)) bounds.push_back(interface);
        }
    }

    // ---- types of declarations ----------------------------------------------------------------

    void Checker::resolve_struct_fields(const ast::StructDecl &decl) {
        // a generic struct's own type names (A and B in Pair<A, B>) are visible in its fields
        Scope generics(scope_);
        Scope *outer = scope_;
        scope_ = &generics;
        declare_generic_params(generics, decl.generic_params);

        StructType *type = struct_types_.at(&decl);
        for (const auto &field : decl.fields) {
            const Type *field_type = field.type ? resolve_type(*field.type) : types_.error();
            type->fields.push_back(
                {.name = field.name, .type = field_type, .is_pub = field.is_pub, .location = field.location});
        }

        scope_ = outer;
    }

    namespace {
        // Literals take on the type around them, so they're best left until the other
        // arguments have said what T is: max(x, 1) with x an i64 makes T an i64, not an i32
        bool waits_for_other_arguments(const ast::Expr &expr) {
            switch (expr.kind) {
                case ast::Expr::Kind::Integer:
                case ast::Expr::Kind::Float:
                case ast::Expr::Kind::Null:
                case ast::Expr::Kind::InitList:
                case ast::Expr::Kind::Lambda:
                    return true;
                case ast::Expr::Kind::Unary: {
                    const auto &operand = ast::as<ast::UnaryExpr>(&expr)->operand;
                    return operand && waits_for_other_arguments(*operand); // -1
                }
                default:
                    return false;
            }
        }

        // Whether a value of type holds a target inside it directly. A pointer or a slice only
        // points at its values, so they don't count: a struct may hold a pointer to its own type.
        bool holds_by_value(const Type *type, const StructType *target, std::unordered_set<const Type *> &visited) {
            if (type == target) return true;
            if (!visited.insert(type).second) return false; // already looked inside this one

            switch (type->kind) {
                case Type::Kind::Struct:
                    for (const auto &field : static_cast<const StructType *>(type)->fields)
                        if (holds_by_value(field.type, target, visited)) return true;
                    return false;
                case Type::Kind::Array:
                    return holds_by_value(static_cast<const ArrayType *>(type)->element, target, visited);
                case Type::Kind::Tuple:
                    for (const Type *element : static_cast<const TupleType *>(type)->elements)
                        if (holds_by_value(element, target, visited)) return true;
                    return false;
                default:
                    return false;
            }
        }
    } // namespace

    void Checker::check_contains_itself(const ast::StructDecl &decl) {
        const StructType *type = struct_types_.at(&decl);

        for (std::size_t i = 0; i < decl.fields.size(); ++i) {
            std::unordered_set<const Type *> visited;
            if (!holds_by_value(type->fields[i].type, type, visited)) continue;

            const auto &field = decl.fields[i];
            auto error = Diagnostic::error("contains-itself", std::format("'{}' contains itself", decl.name))
                             .primary(field.location, std::format("so a '{}' would hold a '{}' forever", decl.name, decl.name))
                             .because("a struct holds its fields directly, so its size would never end");
            if (field.type) {
                const SourceLocation before_type{.file = field.type->location.file,
                                                 .line = field.type->location.line,
                                                 .column = field.type->location.column};
                error.suggest("hold a pointer to it instead", {{before_type, "*"}});
            }
            diags_.report(std::move(error));
            return; // one error per struct is enough
        }
    }

    void Checker::resolve_signature(const ast::FunctionDecl &function, const Type *self_type) {
        Scope generics(scope_);
        Scope *outer = scope_;
        scope_ = &generics;
        // a method's own types come after its struct's: in List<T>, map<U> has T as 0 and U as 1
        const auto extend = generic_extends_.find(&function);
        declare_generic_params(generics, function.generic_params, nullptr,
                               extend != generic_extends_.end() ? extend->second->generic_params.size() : 0);

        std::vector<const Type *> params;
        for (const auto &param : function.params) {
            if (param.is_self) {
                // &self can change the value, so it's passed as a pointer
                const bool is_pointer = param.by_reference && self_type->kind != Type::Kind::Error;
                params.push_back(is_pointer ? types_.pointer_to(self_type) : self_type);
                continue;
            }

            const Type *type = param.type ? resolve_type(*param.type) : types_.error();
            if (param.is_variadic) type = types_.slice_of(type); // nums ...@i32 is a []i32 inside
            params.push_back(type);
        }

        // an inferred result is the error type until the body says what it is, so nothing complains meanwhile
        const Type *result = function.return_type ? resolve_type(*function.return_type) : types_.void_type();
        if (infers_result(function)) {
            result = types_.error();
            if (!is_generic(function)) results_to_infer_.insert(&function);
        }
        const bool is_variadic = !function.params.empty() && function.params.back().is_variadic;
        decl_types_[&function] = types_.function(std::move(params), result, is_variadic, function.is_c_variadic);

        scope_ = outer;
    }

    const Type *Checker::alias_type(const ast::AliasDecl &alias) {
        const auto known = decl_types_.find(&alias);
        if (known != decl_types_.end()) return known->second;

        if (aliases_being_resolved_.contains(&alias)) {
            diags_.report(Diagnostic::error("alias-cycle", std::format("'{}' is defined in terms of itself", alias.name))
                              .primary(alias.name_location)
                              .because("following the aliases leads back here, so they never reach a real type"));
            return types_.error();
        }

        // an alias means the same wherever it's used, so it's resolved among its own file's names
        const InFile in_owner(*this, owner_of(alias));
        aliases_being_resolved_.insert(&alias);

        const Type *type = types_.error();
        // alias List = @list::List names the generic struct itself, so List<i32> still says its type
        const auto *named = ast::as<ast::NamedType>(alias.type.get());
        const Symbol *symbol = nullptr;
        if (named && named->generic_args.empty() && named->path.size() == 1) symbol = scope_->find(named->path[0]);
        if (named && named->generic_args.empty() && named->path.size() == 2)
            symbol = find_in_module(named->path[0], named->path[1], named->location).symbol;
        const auto *structure = symbol && symbol->kind == Symbol::Kind::Struct ? ast::as<ast::StructDecl>(symbol->decl) : nullptr;
        if (structure && !structure->generic_params.empty()) generic_aliases_[&alias] = structure;
        else if (alias.type) type = resolve_type(*alias.type);

        aliases_being_resolved_.erase(&alias);
        decl_types_[&alias] = type;
        return type;
    }

    const Type *Checker::alias_value(const ast::AliasDecl &alias) {
        const auto known = decl_types_.find(&alias);
        if (known != decl_types_.end()) return known->second;

        if (aliases_being_resolved_.contains(&alias)) {
            diags_.report(Diagnostic::error("alias-cycle", std::format("'{}' is defined in terms of itself", alias.name))
                              .primary(alias.name_location)
                              .because("following the aliases leads back here, so they never reach a function"));
            return types_.error();
        }

        const InFile in_owner(*this, owner_of(alias));
        aliases_being_resolved_.insert(&alias);

        const Type *type = alias.target ? check_expression(*alias.target) : types_.error();

        aliases_being_resolved_.erase(&alias);
        decl_types_[&alias] = type;
        return type;
    }

    // ---- written types ----------------------------------------------------------------------------

    const Type *Checker::resolve_type(const ast::TypeExpr &type) {
        const Type *resolved = resolve_type_by_kind(type);
        facts_->written_types[&type] = resolved;
        return resolved;
    }

    // for a type looked at before its expression is checked, so its errors show once
    const Type *Checker::resolve_type_once(const ast::TypeExpr &type) {
        if (const auto known = facts_->written_types.find(&type); known != facts_->written_types.end()) return known->second;
        return resolve_type(type);
    }

    const Type *Checker::resolve_type_by_kind(const ast::TypeExpr &type) {
        // the parser leaves null where it gave up; those already have an error
        const auto resolve = [&](const ast::Ptr<ast::TypeExpr> &part) -> const Type * {
            if (!part) return types_.error();
            return resolve_type(*part);
        };

        switch (type.kind) {
            case ast::TypeExpr::Kind::Named:
                return resolve_named_type(*ast::as<ast::NamedType>(&type));
            case ast::TypeExpr::Kind::Pointer:
                return types_.pointer_to(resolve(ast::as<ast::PointerType>(&type)->pointee));
            case ast::TypeExpr::Kind::Array: {
                const auto *array = ast::as<ast::ArrayType>(&type);
                return types_.array_of(resolve(array->element), array->length);
            }
            case ast::TypeExpr::Kind::Slice:
                return types_.slice_of(resolve(ast::as<ast::SliceType>(&type)->element));
            case ast::TypeExpr::Kind::Tuple: {
                std::vector<const Type *> elements;
                for (const auto &element : ast::as<ast::TupleType>(&type)->elements) elements.push_back(resolve(element));
                return types_.tuple_of(std::move(elements));
            }
            case ast::TypeExpr::Kind::Function: {
                const auto *function = ast::as<ast::FunctionType>(&type);
                std::vector<const Type *> params;
                for (const auto &param : function->params) params.push_back(resolve(param));
                const Type *result = function->result ? resolve(function->result) : types_.void_type();
                return types_.function(std::move(params), result);
            }
            case ast::TypeExpr::Kind::Null:
                return types_.null_type();
            case ast::TypeExpr::Kind::Fails:
                return resolve_fails(*ast::as<ast::FailsType>(&type));
            case ast::TypeExpr::Kind::Optional: {
                const auto &optional = *ast::as<ast::OptionalType>(&type);
                const Type *value = resolve(optional.value);
                if (value->kind == Type::Kind::Pointer) {
                    SourceLocation question = optional.location;
                    question.length = 1;
                    diags_.report(Diagnostic::error("optional-pointer", "a pointer can already be null, so it needs no ?")
                                      .primary(question)
                                      .fix("remove the ?", {{question, ""}}));
                    return value;
                }
                if (is_void(value)) return types_.error();
                return types_.optional(value);
            }
            case ast::TypeExpr::Kind::Union: {
                std::vector<const Type *> parts;
                for (const auto &part : ast::as<ast::UnionType>(&type)->parts) parts.push_back(resolve(part));
                if (std::ranges::any_of(parts, is_error)) return types_.error();
                return types_.union_of(parts);
            }
            case ast::TypeExpr::Kind::Typeof: {
                const auto &of = *ast::as<ast::TypeofType>(&type);
                if (!of.expr) return types_.error();
                // only its type is wanted: it isn't run, so it doesn't count as a use of anything
                const bool outer = std::exchange(body_.in_typeof, true);
                const Type *found = check_expression(*of.expr);
                body_.in_typeof = outer;
                if (is_void(found)) {
                    diags_.report(Diagnostic::error("no-value", "this gives no value, so it has no type to take")
                                      .primary(of.expr->span));
                    return types_.error();
                }
                return found;
            }
        }
        return types_.error();
    }

    // Some names are real types that this checker can't handle yet: generics, interfaces used
    // as types and names from other modules. Those quietly become the error type, which is
    // accepted everywhere, so they cause no false errors until they're supported.
    const Type *Checker::resolve_named_type(const ast::NamedType &named) {
        for (const auto &arg : named.generic_args)
            if (arg) resolve_type(*arg); // so a misspelt name inside <...> is still caught

        if (named.path.size() > 1) {
            const Symbol *owner = scope_->find(named.path[0]);
            if (!owner) {
                // geometry::Vec2: a type from a module
                const SourceLocation module_at{.file = named.location.file,
                                               .line = named.location.line,
                                               .column = named.location.column,
                                               .length = static_cast<std::uint32_t>(named.path[0].size())};
                const ModuleMember member = find_in_module(named.path[0], named.path[1], named.location);
                if (!member.is_module) {
                    report_unknown_module(named.path[0], module_at);
                    return types_.error();
                }
                if (!member.symbol || named.path.size() > 2) return types_.error();
                return type_named_by(*member.symbol, named);
            }

            diags_.report(Diagnostic::error("not-a-type", std::format("'{}::{}' isn't a type", named.path[0], named.path[1]))
                              .primary(named.location)
                              .because(std::format("'{}' has no types inside it, only functions", named.path[0])));
            return types_.error();
        }

        const std::string_view name = named.path[0];
        if (const Type *builtin = types_.builtin(name)) return builtin;
        if (report_bad_integer_width(named)) return types_.error();

        const Symbol *symbol = scope_->find(name);
        if (!symbol) {
            report_unknown_type(named);
            return types_.error();
        }
        return type_named_by(*symbol, named);
    }

    const Type *Checker::type_named_by(const Symbol &symbol, const ast::NamedType &named) {
        switch (symbol.kind) {
            case Symbol::Kind::Struct: {
                const auto *decl = ast::as<ast::StructDecl>(symbol.decl);
                if (!decl->generic_params.empty() || !named.generic_args.empty()) return struct_instance(*decl, named);
                return struct_types_.at(decl);
            }
            case Symbol::Kind::Alias: {
                const auto *alias = ast::as<ast::AliasDecl>(symbol.decl);
                if (!alias->type) break; // alias print = io::println names a function
                const Type *type = alias_type(*alias);
                if (const auto generic = generic_aliases_.find(alias); generic != generic_aliases_.end())
                    return struct_instance(*generic->second, named);
                return type;
            }
            case Symbol::Kind::TypeParameter:
                return symbol.type;
            case Symbol::Kind::Enum:
                return enum_types_.at(ast::as<ast::EnumDecl>(symbol.decl));
            case Symbol::Kind::Interface: {
                // @Shape holds any type that is one, but Key is only decided by the compiler, for bounds
                const auto &interface = *ast::as<ast::InterfaceDecl>(symbol.decl);
                const bool is_builtin = std::ranges::any_of(interface.attributes, [](const auto &a) { return a.name == "builtin"; });
                if (!is_builtin) return types_.interface(interface);
                diags_.report(Diagnostic::error("interface-as-type", std::format("'{}' is only for bounds, not a type", symbol.name))
                                  .primary(named.location)
                                  .because(builtin_interface_rule(interface))
                                  .suggest(std::format("take any type that is one: funct<T: {}>(value @T)", symbol.name)));
                return types_.error();
            }
            case Symbol::Kind::Variable:
            case Symbol::Kind::Parameter:
            case Symbol::Kind::Global:
            case Symbol::Kind::Function:
                break;
        }
        report_not_a_type(named, symbol);
        return types_.error();
    }

    bool Checker::report_bad_integer_width(const ast::NamedType &named) {
        const auto width = written_integer_width(named.path[0]);
        if (!width) return false; // not an integer name at all

        if (*width == 0) {
            diags_.report(Diagnostic::error("bad-integer-width", "an integer needs at least 1 bit").primary(named.location));
            return true;
        }
        if (*width > TypeContext::max_integer_bits) {
            diags_.report(Diagnostic::error("bad-integer-width",
                                            std::format("integers go up to {} bits", TypeContext::max_integer_bits))
                              .primary(named.location)
                              .because("wider integers can't be divided on most machines"));
            return true;
        }
        return false;
    }

    void Checker::report_unknown_type(const ast::NamedType &named) {
        const std::string_view name = named.path[0];
        auto unknown = Diagnostic::error("unknown-type", std::format("unknown type '{}'", name)).primary(named.location);

        // first the types declared in the code, then the built-in ones
        const auto is_type = [](const Symbol &symbol) {
            return symbol.kind == Symbol::Kind::Struct || symbol.kind == Symbol::Kind::Enum ||
                   symbol.kind == Symbol::Kind::Interface || symbol.kind == Symbol::Kind::TypeParameter ||
                   (symbol.kind == Symbol::Kind::Alias && ast::as<ast::AliasDecl>(symbol.decl)->type);
        };
        std::string guess;
        if (const Symbol *close = scope_->closest(name, is_type)) {
            unknown.related(close->location, std::format("'{}' is declared here", close->name));
            guess = close->name;
        } else {
            constexpr std::array<std::string_view, 15> builtins{"bool", "rune", "str", "f32", "f64",
                                                                "i8",   "i16",  "i32", "i64", "i128",
                                                                "u8",   "u16",  "u32", "u64", "u128"};
            std::size_t best_distance = max_typo_distance(name) + 1;
            for (const std::string_view builtin : builtins) {
                const std::size_t distance = edit_distance(name, builtin);
                if (distance < best_distance) {
                    best_distance = distance;
                    guess = builtin;
                }
            }
        }

        if (!guess.empty()) unknown.suggest(std::format("did you mean '{}'?", guess), {{named.location, guess}});
        diags_.report(std::move(unknown));
    }

    void Checker::report_not_a_type(const ast::NamedType &named, const Symbol &symbol) {
        std::string_view what = "a value";
        switch (symbol.kind) {
            case Symbol::Kind::Function: what = "a function"; break;
            case Symbol::Kind::Variable: what = "a variable"; break;
            case Symbol::Kind::Parameter: what = "a parameter"; break;
            case Symbol::Kind::Global: what = "a global variable"; break;
            case Symbol::Kind::Alias: what = "an alias for a function"; break;
            default: break;
        }
        diags_.report(Diagnostic::error("not-a-type", std::format("'{}' is {}, not a type", symbol.name, what))
                          .primary(named.location)
                          .related(symbol.location, "declared here"));
    }

    // level @i32 = 1: checked once, here, and made again for each value that leaves it out
    void Checker::check_field_defaults(const ast::StructDecl &decl) {
        const auto &fields = struct_types_.at(&decl)->fields;
        for (std::size_t i = 0; i < decl.fields.size() && i < fields.size(); ++i) {
            const auto &value = decl.fields[i].default_value;
            if (!value) continue;
            if (!decl.generic_params.empty()) {
                diags_.report(Diagnostic::error("generic-default", "a field of a generic struct can't have a default yet")
                                  .primary(value->span.length ? value->span : value->location)
                                  .because("what it is could depend on the struct's types"));
                continue;
            }
            const Type *type = check_expression(*value, fields[i].type);
            require(*value, type, fields[i].type, decl.fields[i].location);
            note_stored(*value);
        }
    }

    const Type *Checker::global_type(const ast::VarDecl &global) {
        const auto known = decl_types_.find(&global);
        if (known != decl_types_.end()) return known->second;

        if (globals_being_resolved_.contains(&global)) {
            diags_.report(Diagnostic::error("global-cycle", std::format("'{}' is defined in terms of itself", global.name))
                              .primary(global.name_location)
                              .because("working out its value needs its own value first"));
            return types_.error();
        }

        // a global's value is checked among its own file's names, wherever it's first needed from
        const InFile in_owner(*this, owner_of(global));
        globals_being_resolved_.insert(&global);

        const auto &variable = global.variable;
        const Type *type = variable.type ? resolve_type(*variable.type) : nullptr;
        if (variable.value) {
            const Type *value_type = check_expression(*variable.value, type);
            if (type) require(*variable.value, value_type, type, variable.type->location);
            else type = value_type;
            note_stored(*variable.value);
        }
        if (!type) type = types_.error(); // the parser already said it needs a type or a value

        globals_being_resolved_.erase(&global);
        facts_->variable_types[&global.variable] = type;

        decl_types_[&global] = type;
        return type;
    }

    // ---- functions and statements ------------------------------------------------------------------

    bool Checker::infers_result(const ast::FunctionDecl &function) {
        return function.body && function.has_expression_body && !function.return_type;
    }

    const FunctionType &Checker::function_type(const ast::FunctionDecl &function) {
        if (results_to_infer_.contains(&function)) infer_result(function);
        return static_cast<const FunctionType &>(*decl_types_.at(&function));
    }

    // Checked now, wherever the checker had got to, so what's being checked there is put aside
    void Checker::infer_result(const ast::FunctionDecl &function) {
        if (!results_being_inferred_.insert(&function).second) {
            report_calls_itself(function);
            return;
        }
        const Body outer_body = std::exchange(body_, Body{});
        const auto outer_narrowed = std::exchange(narrowed_, {});
        const auto outer_late = std::exchange(late_, {});
        const auto outer_lambdas = std::exchange(lambdas_, {});
        Facts *outer_facts = std::exchange(facts_, &root_facts_);
        const auto *outer_calling = std::exchange(calling_, nullptr);
        const auto *outer_callee = std::exchange(generic_callee_, nullptr);
        const int outer_depth = std::exchange(instance_depth_, 0);
        {
            const InFile in_file(*this, owner_of(function));
            Scope parameters(scope_);
            scope_ = &parameters;
            const auto &placeholder = static_cast<const FunctionType &>(*decl_types_.at(&function));
            const Type *result = check_function_body(function, placeholder, parameters);
            decl_types_[&function] = types_.function(placeholder.params, result, placeholder.is_variadic, placeholder.is_c_variadic);
        }
        instance_depth_ = outer_depth;
        generic_callee_ = outer_callee;
        calling_ = outer_calling;
        facts_ = outer_facts;
        lambdas_ = outer_lambdas;
        late_ = outer_late;
        narrowed_ = outer_narrowed;
        body_ = outer_body;
        results_being_inferred_.erase(&function);
        results_to_infer_.erase(&function);
        checked_functions_.insert(&function);
    }

    void Checker::report_calls_itself(const ast::FunctionDecl &function) {
        diags_.report(Diagnostic::error("calls-itself", std::format("'{}' needs its return type written", function.name))
                          .primary(function.name_location, "its type comes from what it returns, which needs that type first")
                          .because("a function written = expr gets its type from expr, and this one calls itself to work it out")
                          .suggest(std::format("write the type it returns after the parameters: funct {}(...) @Type = ...", function.name)));
    }

    void Checker::check_function(const ast::FunctionDecl &function) {
        if (!function.body) return; // declared only, as with C functions
        if (is_generic(function)) return; // checked for each set of types it's used with
        if (checked_functions_.contains(&function)) return;
        if (results_to_infer_.contains(&function)) {
            infer_result(function);
            return;
        }

        // The parameters live in their own scope, around the body's block. Their written types
        // were already checked with the signature.
        Scope parameters(scope_);
        Scope *outer = scope_;
        scope_ = &parameters;
        check_function_body(function, function_type(function), parameters);
        scope_ = outer;
    }

    const Type *Checker::check_function_body(const ast::FunctionDecl &function, const FunctionType &type, Scope &parameters) {
        for (std::size_t i = 0; i < function.params.size(); ++i) {
            const auto &param = function.params[i];
            declare(parameters, Symbol{.kind = Symbol::Kind::Parameter,
                                       .name = param.name,
                                       .location = param.name_location,
                                       .type = type.params[i]});
        }

        const Type *result = check_body(*function.body, infers_result(function) ? nullptr : type.result, function.return_type.get());

        if (!gives_nothing(result) && !always_returns(*function.body)) {
            auto error = Diagnostic::error("missing-return",
                                           std::format("'{}' can reach its end without returning a value", function.name))
                             .primary(function.name_location);
            if (function.return_type)
                error.related(function.return_type->location, std::format("it returns '{}'", to_string(*result)));
            diags_.report(std::move(error.suggest("add a return at the end")));
        }
        return result;
    }

    const Type *Checker::check_body(const ast::Stmt &body, const Type *result, const ast::TypeExpr *written_result) {
        const Body outer = body_;
        body_ = Body{.result = result, .written_result = written_result, .loop_depth = 0};
        const std::size_t errors_before = diags_.error_count();
        check_statement(body);
        decide_moves();
        if (diags_.error_count() == errors_before) warn_unchanged_vars(); // a lint: only for code that's otherwise fine
        const Type *found = body_.result ? body_.result : types_.void_type();
        body_ = outer;
        return found;
    }

    bool Checker::always_returns(const ast::Stmt &stmt) const {
        switch (stmt.kind) {
            case ast::Stmt::Kind::Return:
            case ast::Stmt::Kind::Fail:
                return true;
            case ast::Stmt::Kind::Block:
                for (const auto &inner : ast::as<ast::BlockStmt>(&stmt)->statements)
                    if (inner && always_returns(*inner)) return true;
                return false;
            case ast::Stmt::Kind::If: {
                // only when both branches do
                const auto *if_stmt = ast::as<ast::IfStmt>(&stmt);
                if (!if_stmt->then_branch || !if_stmt->else_branch) return false;
                return always_returns(*if_stmt->then_branch) && always_returns(*if_stmt->else_branch);
            }
            case ast::Stmt::Kind::While: {
                // `while true` never ends by itself, so whatever comes after can't be reached
                const auto *condition = ast::as<ast::BoolExpr>(ast::as<ast::WhileStmt>(&stmt)->condition.get());
                return condition && condition->value;
            }
            case ast::Stmt::Kind::Expr: {
                // a switch where every case returns, and some case always runs: it has an else,
                // or it's on an enum or union, where every part must have a case
                const auto *switch_expr = ast::as<ast::SwitchExpr>(ast::as<ast::ExprStmt>(&stmt)->expr.get());
                if (!switch_expr || !switch_expr->subject || switch_expr->cases.empty()) return false;
                const bool has_else = std::ranges::any_of(switch_expr->cases, [](const auto &arm) { return arm.is_else(); });
                const Type::Kind subject = checked_type(*switch_expr->subject)->kind;
                if (!has_else && subject != Type::Kind::Enum && subject != Type::Kind::Union) return false;
                return std::ranges::all_of(switch_expr->cases, [&](const auto &arm) { return arm.body && always_returns(*arm.body); });
            }
            default:
                return false;
        }
    }

    void Checker::check_block(const ast::BlockStmt &block) {
        Scope inner(scope_);
        Scope *outer = scope_;
        scope_ = &inner;
        const auto saved = narrowed_; // what's learned inside stays inside

        for (const auto &stmt : block.statements)
            if (stmt) check_statement(*stmt);

        std::erase_if(late_, [&](const auto &entry) { return inner.declares(entry.first); }); // gone with the block

        narrowed_ = saved;
        scope_ = outer;
    }

    // Inside each branch, what the condition says holds. When one branch always leaves, it also
    // holds after the if: after if x == null { return }, x isn't null.
    void Checker::check_if(const ast::IfStmt &if_stmt) {
        check_condition(if_stmt.condition);
        const Narrowing narrowing = if_stmt.condition ? narrowing_of(*if_stmt.condition) : Narrowing{};
        const auto saved = narrowed_;

        const LateStates late_before = late_;

        narrow(narrowing.when_true);
        if (if_stmt.then_branch) check_block(*if_stmt.then_branch);
        narrowed_ = saved;
        const LateStates after_then = std::exchange(late_, late_before);

        narrow(narrowing.when_false);
        if (if_stmt.else_branch) check_statement(*if_stmt.else_branch);
        narrowed_ = saved;

        const bool then_leaves = if_stmt.then_branch && always_leaves(*if_stmt.then_branch);
        const auto *else_block = ast::as<ast::BlockStmt>(if_stmt.else_branch.get());
        const bool else_leaves = else_block && always_leaves(*else_block);

        // a const set in both branches is set after; in one, it may be
        std::vector<LateStates> ways;
        if (!then_leaves) ways.push_back(after_then);
        if (!else_leaves) ways.push_back(late_);
        if (ways.empty()) ways.push_back(after_then); // nothing after this can run anyway
        merge_late(late_before, ways);
        if (then_leaves && !else_leaves) narrow(narrowing.when_false);
        if (else_leaves && !then_leaves) narrow(narrowing.when_true);
    }

    void Checker::check_statement(const ast::Stmt &stmt) {
        switch (stmt.kind) {
            case ast::Stmt::Kind::Block:
                check_block(*ast::as<ast::BlockStmt>(&stmt));
                break;
            case ast::Stmt::Kind::Expr: {
                const auto &expr = ast::as<ast::ExprStmt>(&stmt)->expr;
                const Type *type = check_child(expr);
                if (expr && !errors_of(type).empty()) report_ignored_error(*expr, type);
                break;
            }
            case ast::Stmt::Kind::Fail:
                check_fail(*ast::as<ast::FailStmt>(&stmt));
                break;
            case ast::Stmt::Kind::Var: {
                const auto &variable = ast::as<ast::VarStmt>(&stmt)->variable;
                check_variable(variable);
                if (!variable.is_const && variable.value && !body_.in_typeof && !ast::is_skipped(variable))
                    body_.vars.emplace_back(&variable, stmt.location);
                break;
            }
            case ast::Stmt::Kind::Assign:
                check_assign(*ast::as<ast::AssignStmt>(&stmt));
                break;
            case ast::Stmt::Kind::If:
                check_if(*ast::as<ast::IfStmt>(&stmt));
                break;
            case ast::Stmt::Kind::While: {
                // a variable the loop sets can't be relied on, even in its condition, which runs again after
                const auto *while_stmt = ast::as<ast::WhileStmt>(&stmt);
                if (while_stmt->body) forget_narrowing_assigned_in(*while_stmt->body);
                const auto saved = narrowed_;
                const LateStates late_before = late_;
                check_condition(while_stmt->condition);
                if (while_stmt->condition) narrow(narrowing_of(*while_stmt->condition).when_true);
                ++body_.loop_depth;
                if (while_stmt->body) check_block(*while_stmt->body);
                --body_.loop_depth;
                narrowed_ = saved;
                maybe_ran(late_before);
                break;
            }
            case ast::Stmt::Kind::For:
                check_for(*ast::as<ast::ForStmt>(&stmt));
                break;
            case ast::Stmt::Kind::Unpack:
                check_unpack(*ast::as<ast::UnpackStmt>(&stmt));
                break;
            case ast::Stmt::Kind::Return:
                check_return(*ast::as<ast::ReturnStmt>(&stmt));
                break;
            case ast::Stmt::Kind::Defer: {
                // it runs at the end of the block, when what's known here may no longer be true
                const auto &body = ast::as<ast::DeferStmt>(&stmt)->body;
                const bool outer_in_defer = std::exchange(body_.in_defer, true);
                const auto saved = std::exchange(narrowed_, {});
                const LateStates late_before = late_;
                if (body) check_statement(*body);
                narrowed_ = saved;
                maybe_ran(late_before);
                body_.in_defer = outer_in_defer;
                break;
            }
            case ast::Stmt::Kind::Break:
            case ast::Stmt::Kind::Continue:
                if (body_.loop_depth == 0) {
                    const std::string_view word = stmt.kind == ast::Stmt::Kind::Break ? "break" : "continue";
                    diags_.report(Diagnostic::error("outside-loop", std::format("'{}' only works inside a loop", word))
                                      .primary(stmt.location));
                }
                break;
        }
    }

    void Checker::check_variable(const ast::Variable &variable) {
        // the value first, so `var x = x` can't see the x it declares
        const Type *type = variable.type ? resolve_type(*variable.type) : nullptr;
        if (variable.value) {
            const Type *value_type = check_expression(*variable.value, type);
            if (type) {
                require(*variable.value, value_type, type, variable.type->location);
            } else if (is_void(value_type)) {
                diags_.report(Diagnostic::error("no-value", "this gives no value to store").primary(variable.value->span));
                type = types_.error();
            } else {
                type = value_type;
            }
        }
        if (!type) type = types_.error(); // the parser already said it needs a type or a value
        facts_->variable_types[&variable] = type;
        if (variable.value) note_stored(*variable.value);

        const bool is_literal = !variable.value || variable.value->kind == ast::Expr::Kind::String ||
                                variable.value->kind == ast::Expr::Kind::Construct;
        if (ast::is_skipped(variable)) return; // const _ = save(): only what it does matters, and the value goes straight away
        body_.locals[&variable] = Body::Local{.loop_depth = body_.loop_depth, .may_own = !is_literal, .reads = {}};
        const bool is_late = variable.is_const && !variable.value;
        declare_local(Symbol{.kind = Symbol::Kind::Variable,
                             .name = variable.name,
                             .location = variable.name_location,
                             .type = type,
                             .is_const = variable.is_const,
                             .variable = &variable,
                             .is_late = is_late});
        if (is_late)
            if (const Symbol *declared = scope_->find(variable.name); declared && declared->variable == &variable)
                late_[declared] = Late{.loop_depth = body_.loop_depth};
    }

    void Checker::check_for(const ast::ForStmt &loop) {
        if (!loop.iterable) return;
        if (loop.body) forget_narrowing_assigned_in(*loop.body);
        const Type *type = loop.is_range() ? check_range(loop) : check_list(loop);
        const Type *position = types_.builtin("u64");
        facts_->loop_types[&loop] = LoopTypes{.value = type, .position = position};

        // the loop's names belong to the loop, so they're gone after it
        Scope names(scope_);
        Scope *outer = scope_;
        scope_ = &names;
        if (loop.index) {
            declare_local(Symbol{.kind = Symbol::Kind::Variable,
                                 .name = loop.index->name,
                                 .location = loop.index->location,
                                 .type = position,
                                 .is_const = true,
                                 .is_loop_name = true});
        }
        if (loop.parts.empty()) {
            declare_local(Symbol{.kind = Symbol::Kind::Variable,
                                 .name = loop.value.name,
                                 .location = loop.value.location,
                                 .type = type,
                                 .is_const = !loop.by_reference, // each pass gets the next one; changing it would change nothing
                                 .is_loop_name = true,
                                 .is_element = !loop.is_range()});
        } else {
            const auto *tuple = type->kind == Type::Kind::Tuple ? static_cast<const TupleType *>(type) : nullptr;
            if (!is_error(type) && (!tuple || tuple->elements.size() != loop.parts.size())) {
                diags_.report(Diagnostic::error("cant-unpack", tuple ? std::format("each value has {} parts, but {} given",
                                                                                   tuple->elements.size(),
                                                                                   loop.parts.size() == 1 ? "1 name is" : std::format("{} names are", loop.parts.size()))
                                                                     : std::format("each value is a '{}', not a tuple", to_string(*type)))
                                  .primary(loop.value.location));
            }
            for (std::size_t i = 0; i < loop.parts.size(); ++i) {
                const bool fits = tuple && tuple->elements.size() == loop.parts.size();
                declare_local(Symbol{.kind = Symbol::Kind::Variable,
                                     .name = loop.parts[i].name,
                                     .location = loop.parts[i].location,
                                     .type = fits ? tuple->elements[i] : types_.error(),
                                     .is_const = !loop.by_reference,
                                     .is_loop_name = true,
                                     .is_element = true});
            }
        }

        const LateStates late_before = late_;
        ++body_.loop_depth;
        if (loop.body) check_block(*loop.body);
        --body_.loop_depth;
        maybe_ran(late_before);
        scope_ = outer;
    }

    // for i in 0..10 by 2: the start, end and step are one integer type, i32 unless one of them says otherwise
    const Type *Checker::check_range(const ast::ForStmt &loop) {
        const ast::Expr &start = *loop.iterable;
        const ast::Expr &end = *loop.range_end;

        // whichever isn't a plain number decides the type: in 0..list.len, the u64 of .len
        const bool start_decides = !waits_for_other_arguments(start) || waits_for_other_arguments(end);
        const ast::Expr &first = start_decides ? start : end;
        const ast::Expr &second = start_decides ? end : start;
        const Type *type = check_expression(first);
        if (!is_error(type) && !is_integer(type)) {
            diags_.report(Diagnostic::error("bad-range", std::format("a range counts with integers, but this is '{}'", to_string(*type)))
                              .primary(first.span));
            type = types_.error();
        }
        const Type *second_type = check_expression(second, is_error(type) ? nullptr : type);
        if (!is_error(type)) require(second, second_type, type, first.span);

        if (loop.step) {
            const Type *step_type = check_expression(*loop.step, is_error(type) ? nullptr : type);
            if (!is_error(type)) require(*loop.step, step_type, type, first.span);
            const auto *literal = ast::as<ast::IntegerExpr>(loop.step.get());
            if (literal && integer_value(literal->text) == 0) {
                diags_.report(Diagnostic::error("zero-step", "a step of 0 never gets anywhere")
                                  .primary(loop.step->span)
                                  .suggest("count up with a positive step, or down with a negative one"));
            }
        }

        // 10..0 counts nothing unless it's told to go down
        const auto *from = ast::as<ast::IntegerExpr>(&start);
        const auto *to = ast::as<ast::IntegerExpr>(&end);
        if (from && to && !loop.step && integer_value(from->text) > integer_value(to->text)) {
            SourceLocation after_end = end.span;
            after_end.column += after_end.length;
            after_end.length = 0;
            diags_.report(Diagnostic::warning("empty-range", "this range is empty, so the loop never runs")
                              .primary(end.span, "the end is below the start")
                              .because("a range counts up by 1 unless it's given a step")
                              .fix("count down instead", {Edit{after_end, " by -1"}}));
        }
        return is_error(type) ? types_.error() : type;
    }

    // for x in list: the elements of an array or slice
    const Type *Checker::check_list(const ast::ForStmt &loop) {
        const ast::Expr &list = *loop.iterable;
        // for word in {"a", "b"}: an array of what the items are
        const Type *expected = nullptr;
        if (const auto *items = ast::as<ast::InitListExpr>(&list); items && !items->type && !items->elements.empty())
            if (const Type *element = literal_element_type(*items)) expected = types_.array_of(element, items->elements.size());
        const Type *type = check_expression(list, expected);
        if (is_error(type)) return type;

        switch (type->kind) {
            case Type::Kind::Array:
                if (loop.by_reference) {
                    const Symbol *constant = nullptr;
                    mark_changed(list);
                    const bool in_const_field = report_const_field(list, std::format("&{}", loop.value.name));
                    if (!in_const_field && !is_assignable(list, &constant)) {
                        auto error = Diagnostic::error("cant-change", "the elements can't be changed here, so &x doesn't work")
                                         .primary(list.span);
                        if (constant) error.related(constant->location, std::format("'{}' is a const", constant->name));
                        diags_.report(std::move(error.suggest(std::format("loop with 'for {} in' to only read them", loop.value.name))));
                    }
                }
                return static_cast<const ArrayType *>(type)->element;
            case Type::Kind::Slice:
                return static_cast<const SliceType *>(type)->element;
            case Type::Kind::Str:
                // each character as a rune, and with for i, r, the byte it starts at
                if (loop.by_reference) {
                    diags_.report(Diagnostic::error("cant-change", "a str's characters can't be changed in place")
                                      .primary(loop.value.location)
                                      .because("a character takes 1 to 4 bytes, so one can't always be swapped for another")
                                      .suggest("build a new str with a string::Builder"));
                }
                return types_.rune();
            case Type::Kind::Struct:
                // for x in names: anything with funct all(self) @[]T, such as a List
                if (const auto source = items_of(list, type)) {
                    facts_->loop_sources[&loop] = source->first;
                    return source->second;
                }
                [[fallthrough]];
            default:
                diags_.report(Diagnostic::error("cant-loop", std::format("'{}' can't be looped over", to_string(*type)))
                                  .primary(list.span)
                                  .because("a for loop goes through an array, a slice, a str or a List, or counts through a "
                                           "range like 0..10"));
                return types_.error();
        }
    }

    // What for x in names and names[i] go through: names.all(), for a struct with funct
    // all(self) @[]T, such as a List. Gives the method and what each item is.
    std::optional<std::pair<LoopSource, const Type *>> Checker::items_of(const ast::Expr &object, const Type *type) {
        const ast::FunctionDecl *all = find_method(type, "all");
        if (!all || all->params.size() != 1 || !all->params.front().is_self) return std::nullopt;
        const Instance *instance = generic_extends_.contains(all) ? instantiate_method(*all, type, object.location) : nullptr;
        const Type *values = instance ? instance->type->result : function_type(*all).result;
        if (values->kind != Type::Kind::Slice) return std::nullopt;
        check_method_is_visible(*all, object.span);
        if (all->params.front().by_reference) mark_changed(object);
        return std::pair{LoopSource{.method = all, .instance = instance}, static_cast<const SliceType *>(values)->element};
    }

    void Checker::check_unpack(const ast::UnpackStmt &unpack) {
        if (!unpack.value) return;
        const Type *type = check_expression(*unpack.value);
        const std::size_t names = unpack.variables.size();

        // from the first name to the end of the last, when they're on one line
        SourceLocation names_span = unpack.variables.front().name_location;
        const SourceLocation &last = unpack.variables.back().name_location;
        if (last.line == names_span.line) names_span.length = last.column + last.length - names_span.column;

        std::vector<const Type *> parts(names, types_.error());
        if (type->kind == Type::Kind::Tuple) {
            const auto &elements = static_cast<const TupleType *>(type)->elements;
            if (elements.size() == names) {
                parts = elements;
            } else {
                diags_.report(Diagnostic::error("unpack-count", std::format("'{}' has {} parts but {} {}", to_string(*type),
                                                                            elements.size(), names, names == 1 ? "name" : "names"))
                                  .primary(unpack.value->span)
                                  .related(names_span, "the names")
                                  .suggest(elements.size() > names ? "use _ for a part you don't need" : "remove the names that have no part"));
            }
        } else if (!is_error(type)) {
            diags_.report(Diagnostic::error("not-a-tuple", std::format("'{}' isn't a tuple, so it can't be taken apart", to_string(*type)))
                              .primary(unpack.value->span)
                              .related(names_span, "the names")
                              .suggest(std::format("give it one name: {} x = ...", unpack.variables.front().is_const ? "const" : "var")));
        }
        note_stored(*unpack.value); // the whole tuple is kept, then shared out between the names

        for (std::size_t i = 0; i < names; ++i) {
            const ast::Variable &variable = unpack.variables[i];
            if (ast::is_skipped(variable)) continue;
            facts_->variable_types[&variable] = parts[i];
            body_.locals[&variable] = Body::Local{.loop_depth = body_.loop_depth, .may_own = true, .reads = {}};
            declare_local(Symbol{.kind = Symbol::Kind::Variable,
                                 .name = variable.name,
                                 .location = variable.name_location,
                                 .type = parts[i],
                                 .is_const = variable.is_const,
                                 .variable = &variable});
        }
    }

    void Checker::explain_constant(Diagnostic &error, const Symbol &constant) const {
        if (constant.is_case_name) {
            error.related(constant.location, "named by the case here")
                .because("it's the switch's subject itself")
                .suggest(std::format("copy it into a var to change it: var changed = {}", constant.name));
            return;
        }
        if (!constant.is_loop_name) {
            error.related(constant.location, "declared with const here");
            return;
        }
        error.related(constant.location, "the loop gives it a new value each time round");
        if (constant.is_element) {
            SourceLocation before = constant.location;
            before.length = 0;
            error.fix(std::format("write &{} to change the list's elements", constant.name), {Edit{before, "&"}});
        } else {
            error.suggest(std::format("copy it into a var to change it: var n = {}", constant.name));
        }
    }

    void Checker::check_assign(const ast::AssignStmt &assign) {
        if (!assign.target || !assign.value) return;
        if (check_late_assign(assign)) return;
        if (is_copied_capture(*assign.target)) {
            const auto *name = ast::as<ast::NameExpr>(assign.target.get());
            check_expression(*assign.value);
            diags_.report(Diagnostic::error("changes-copy", std::format("the lambda has its own copy of '{}', so this changes nothing outside it",
                                                                        name->path[0]))
                              .primary(assign.target->span)
                              .suggest(std::format("share it to change it: add with &{} before the lambda's body", name->path[0])));
            return;
        }
        // x = ... sets all of a narrowed x, so x is the whole union here; x += 1 changes the part it holds
        const Symbol *narrowed = nullptr;
        if (const auto *name = ast::as<ast::NameExpr>(assign.target.get()); name && name->path.size() == 1 && assign.op == TokenKind::Eq) {
            if (const Symbol *symbol = scope_->find(name->path[0])) narrowed_.erase(symbol);
            forget_fields(*assign.target);
            narrowed = narrowable(*assign.target);
        }
        // p.name = ... the same: what was known of p.name, and of its own fields, is gone
        const bool sets_field = assign.target->kind == ast::Expr::Kind::Member;
        if (sets_field) {
            const auto &member = *ast::as<ast::MemberExpr>(assign.target.get());
            if (member.object) check_expression(*member.object);
            forget_fields(*assign.target);
            if (assign.op == TokenKind::Eq) narrowed = narrowable(*assign.target);
        }
        const Type *target = check_expression(*assign.target);
        const Type *value = check_expression(*assign.value, target);
        // afterwards it's what was put in: after x = 5, x is an i32
        if (narrowed && !is_error(value) && value != target && fits_in_union(value, target)) narrowed_[narrowed] = value;

        // s = ... writes s; it doesn't read what was there, so it doesn't keep s from moving earlier
        if (const auto *name = ast::as<ast::NameExpr>(assign.target.get()); name && assign.op == TokenKind::Eq) {
            if (const auto read = body_.reads.find(name); read != body_.reads.end()) {
                auto &local = body_.locals[read->second.first];
                std::erase_if(local.reads, [&](const Body::Read &r) { return r.order == read->second.second; });
                if (assign.value->kind != ast::Expr::Kind::String) local.may_own = true;
                body_.reads.erase(read);
            }
        }

        const Symbol *constant = nullptr;
        mark_changed(*assign.target);
        if (report_const_field(*assign.target, "this")) return;
        if (!is_assignable(*assign.target, &constant)) {
            auto error = Diagnostic::error("not-assignable", "can't assign to this").primary(assign.target->span);
            if (constant) {
                error = Diagnostic::error("assign-to-const", std::format("'{}' can't change", constant->name))
                            .primary(assign.target->span);
                explain_constant(error, *constant);
            } else {
                error.because("only variables, fields, array elements and *pointer can be assigned to");
            }
            diags_.report(std::move(error));
            return;
        }

        // text += "more": the text is joined into new text, so what's added is only read
        const bool joins = assign.op == TokenKind::PlusEq && target == types_.str();
        if (assign.op != TokenKind::Eq && !is_error(target) && !is_number(target) && !joins) {
            diags_.report(Diagnostic::error("bad-operand", std::format("'{}' needs a number, but this is '{}'",
                                                                       spelling(assign.op), to_string(*target)))
                              .primary(assign.target->span));
            return;
        }
        // x &= mask and x <<= 2 work on whole numbers only, as & and << do
        const bool bitwise = assign.op == TokenKind::PercentEq || assign.op == TokenKind::AmpEq || assign.op == TokenKind::PipeEq ||
                             assign.op == TokenKind::CaretEq || assign.op == TokenKind::LtLtEq || assign.op == TokenKind::GtGtEq;
        if (bitwise && !is_error(target) && !is_integer(target)) {
            diags_.report(Diagnostic::error("bad-operand", std::format("'{}' needs integers, but this is '{}'", spelling(assign.op),
                                                                       to_string(*target)))
                              .primary(assign.target->span));
            return;
        }
        // x <<= n: n can be any whole number, as in x << n
        const bool shifts = assign.op == TokenKind::LtLtEq || assign.op == TokenKind::GtGtEq;
        if (shifts && is_integer(value)) return;
        require(*assign.value, value, target);
        if (!joins) note_stored(*assign.value);
    }

    void Checker::check_condition(const ast::Ptr<ast::Expr> &condition) {
        if (!condition) return;
        const Type *type = check_expression(*condition, types_.bool_type());
        if (type == types_.bool_type() || is_error(type)) return;

        auto error = Diagnostic::error("condition-not-bool",
                                       std::format("a condition must be 'bool', but this is '{}'", to_string(*type)))
                         .primary(condition->span);

        // the end of the condition, to add a comparison after it
        const auto &span = condition->span;
        const SourceLocation end{.file = span.file, .line = span.line, .column = span.column + span.length};
        if (span.length > 0 && is_number(type)) error.suggest("compare it with zero", {{end, " != 0"}});
        if (span.length > 0 && type->kind == Type::Kind::Pointer) error.suggest("compare it with null", {{end, " != null"}});
        diags_.report(std::move(error));
    }

    void Checker::check_return(const ast::ReturnStmt &stmt) {
        // a lambda written `= expr` without a return type takes the type of what it returns
        if (!body_.result) {
            body_.result = stmt.value ? check_expression(*stmt.value) : types_.void_type();
            if (stmt.value) note_stored(*stmt.value);
            return;
        }

        const std::optional<SourceLocation> written =
            body_.written_result ? std::optional(body_.written_result->location) : std::nullopt;

        if (!stmt.value) {
            if (gives_nothing(body_.result) || is_error(body_.result)) return;
            auto error = Diagnostic::error("missing-value", std::format("this must return a '{}'", to_string(*body_.result)))
                             .primary(stmt.location);
            if (written) error.related(*written, "the return type");
            diags_.report(std::move(error));
            return;
        }

        if (gives_nothing(body_.result)) {
            // `funct shout() = print("HEY")` hands back a call that gives nothing, which is fine
            const Type *value = check_expression(*stmt.value);
            if (is_void(value) || is_error(value)) return;
            diags_.report(Diagnostic::error("unexpected-value", "this function doesn't return a value")
                              .primary(stmt.value->span)
                              .suggest("give it a return type, as in funct name() @i32"));
            return;
        }
        const Type *value = check_expression(*stmt.value, body_.result);
        // return err in a function that fails: errors go out with fail, so it's clear where they're made
        const auto errors = errors_of(body_.result);
        const auto value_parts = parts_of(value);
        const bool only_errors = !errors.empty() && !is_error(value) && std::ranges::all_of(value_parts, [&](const Type *part) {
            return std::ranges::find(errors, part) != errors.end();
        });
        if (only_errors) {
            SourceLocation keyword = stmt.location;
            keyword.length = 6;
            diags_.report(Diagnostic::error("return-error", "an error is given with fail, not return")
                              .primary(stmt.value->span, std::format("this is '{}', an error", to_string(*value)))
                              .fix("use fail", {Edit{keyword, "fail"}}));
            return;
        }
        require(*stmt.value, value, body_.result, written);
        body_.returning = true;
        note_stored(*stmt.value);
        body_.returning = false;
    }

    // ---- expressions --------------------------------------------------------------------------

    const Type *Checker::check_expression(const ast::Expr &expr, const Type *expected) {
        // a literal going into a union becomes the part it fits: the 5 in var x @i32 | str = 5
        if (expected && expected->kind == Type::Kind::Union)
            expected = part_for_literal(expr, static_cast<const UnionType &>(*expected));
        const Type *type = check_by_kind(expr, expected);
        facts_->expression_types[&expr] = type;
        if (!is_error(type) && is_new_value(expr) && needs_drop(type)) facts_->temporaries.insert(&expr);
        return type;
    }

    const Type *Checker::check_child(const ast::Ptr<ast::Expr> &expr, const Type *expected) {
        if (!expr) return types_.error(); // the parser left a gap where it gave up
        return check_expression(*expr, expected);
    }

    const Type *Checker::check_by_kind(const ast::Expr &expr, const Type *expected) {
        switch (expr.kind) {
            case ast::Expr::Kind::Integer:
                return check_integer_literal(*ast::as<ast::IntegerExpr>(&expr), expected, nullptr);
            case ast::Expr::Kind::Float:
                if (expected && expected->kind == Type::Kind::Float) return expected;
                return types_.builtin("f64");
            case ast::Expr::Kind::String:
                warn_if_meant_as_format(*ast::as<ast::StringExpr>(&expr));
                // a string literal always ends in \0, so it also works as a C string
                if (expected && expected == types_.pointer_to(types_.builtin("u8"))) return expected;
                return types_.str();
            case ast::Expr::Kind::Char:
                return check_char_literal(*ast::as<ast::CharExpr>(&expr), expected);
            case ast::Expr::Kind::Bool:
                return types_.bool_type();
            case ast::Expr::Kind::Null:
                return check_null(*ast::as<ast::NullExpr>(&expr), expected);
            case ast::Expr::Kind::Name:
                return check_name(*ast::as<ast::NameExpr>(&expr));
            case ast::Expr::Kind::Unary:
                return check_unary(*ast::as<ast::UnaryExpr>(&expr), expected);
            case ast::Expr::Kind::Binary:
                return check_binary(*ast::as<ast::BinaryExpr>(&expr), expected);
            case ast::Expr::Kind::Call:
                return check_call(*ast::as<ast::CallExpr>(&expr), expected);
            case ast::Expr::Kind::Member:
                return check_member(*ast::as<ast::MemberExpr>(&expr));
            case ast::Expr::Kind::Index:
                return check_index(*ast::as<ast::IndexExpr>(&expr));
            case ast::Expr::Kind::Slice:
                return check_slice(*ast::as<ast::SliceExpr>(&expr));
            case ast::Expr::Kind::Switch:
                return check_switch(*ast::as<ast::SwitchExpr>(&expr), expected);
            case ast::Expr::Kind::Is:
                return check_is(*ast::as<ast::IsExpr>(&expr));
            case ast::Expr::Kind::Try:
                return check_try(*ast::as<ast::TryExpr>(&expr));
            case ast::Expr::Kind::Else:
                return check_else(*ast::as<ast::ElseExpr>(&expr), expected);
            case ast::Expr::Kind::If:
                return check_if_expression(*ast::as<ast::IfExpr>(&expr), expected);
            case ast::Expr::Kind::Tuple:
                return check_tuple(*ast::as<ast::TupleExpr>(&expr), expected);
            case ast::Expr::Kind::Construct:
                return check_construct(*ast::as<ast::ConstructExpr>(&expr));
            case ast::Expr::Kind::InitList:
                return check_init_list(*ast::as<ast::InitListExpr>(&expr), expected);
            case ast::Expr::Kind::Sizeof: {
                const auto &type = ast::as<ast::SizeofExpr>(&expr)->type;
                if (type) resolve_type(*type);
                return types_.builtin("u64");
            }
            case ast::Expr::Kind::Lambda:
                return check_lambda(*ast::as<ast::LambdaExpr>(&expr), expected);
            case ast::Expr::Kind::Format:
                return check_format(*ast::as<ast::FormatExpr>(&expr));
        }
        return types_.error();
    }

    // Numbers, bool, rune, str and enums can go in an f-string, and anything made of them. A struct
    // or interface can say how it looks with funct to_text(self) @str.
    const Type *Checker::check_format(const ast::FormatExpr &format) {
        bool has_value = false;
        for (const auto &part : format.parts) {
            if (!part.value) continue;
            has_value = true;
            const Type *type = check_expression(*part.value, nullptr);
            if (type->kind == Type::Kind::Error) continue;

            const auto parts = parts_of(type);
            const Type *blocker = nullptr;
            if (type == types_.null_type() || !can_format(type, blocker)) {
                auto error = Diagnostic::error("cant-format", std::format("'{}' can't go in an f-string", to_string(*type)))
                                 .primary(part.value->span.length ? part.value->span : part.value->location,
                                          std::format("this is '{}'", to_string(*type)));
                if (blocker && blocker != type)
                    error.because(std::format("it holds a '{}', which can't be turned into text", to_string(*blocker)));
                else if (blocker && blocker->kind == Type::Kind::Struct)
                    error.because("some of its fields aren't pub, so it can't be shown from here")
                        .suggest("give it a funct to_text(self) @str, which says how it looks");
                else if (blocker && blocker->kind == Type::Kind::Interface)
                    error.because(std::format("what a '{}' holds could be any type that is one", to_string(*blocker)))
                        .suggest(std::format("add funct to_text(self) @str to {}, so each type says how it looks", to_string(*blocker)));
                else
                    error.because("numbers, bool, rune, str, enums, and lists, tuples, structs and unions of those can be "
                                  "turned into text");
                if (type == types_.pointer_to(types_.builtin("u8"))) error.suggest("if it's a C string, make it a str with @str(...)");
                diags_.report(std::move(error));
                continue;
            }
            if (part.zeros && !std::ranges::all_of(parts, [&](const Type *p) { return is_number(p); }))
                diags_.report(Diagnostic::error("bad-format", std::format("Zeros only pad numbers, not '{}'", to_string(*type)))
                                  .primary(part.format_location)
                                  .suggest("pad it with spaces instead, as in {x:8}"));
            const bool has_float = std::ranges::any_of(parts, [](const Type *p) { return p->kind == Type::Kind::Float; });
            if (part.decimals && !has_float) {
                diags_.report(Diagnostic::error("bad-format", std::format("Decimals are only for floats, not '{}'", to_string(*type)))
                           .primary(part.format_location)
                           .fix("leave it out", {Edit{part.format_location, ""}}));
            }
        }

        if (!has_value) {
            SourceLocation f = format.location;
            f.length = 1;
            diags_.report(Diagnostic::warning("plain-f-string", "This f-string has nothing to fill in")
                       .primary(f)
                       .because("without a {value} in it, it's the same text as a plain string, which costs nothing to make")
                       .fix("make it a plain string", {Edit{f, ""}}));
        }
        return types_.str();
    }

    // What an f-string can show: plain values, and lists, tuples, unions and structs made of them.
    // A struct with funct to_text(self) @str shows that instead. blocker is what can't be shown.
    bool Checker::can_format(const Type *type, const Type *&blocker) {
        const auto all = [&](const auto &types) { return std::ranges::all_of(types, [&](const Type *t) { return can_format(t, blocker); }); };
        switch (type->kind) {
            case Type::Kind::Integer:
            case Type::Kind::Float:
            case Type::Kind::Bool:
            case Type::Kind::Rune:
            case Type::Kind::Enum:
            case Type::Kind::Null:
            case Type::Kind::Str:
            case Type::Kind::Error:
                return true;
            case Type::Kind::Union: return all(static_cast<const UnionType *>(type)->parts);
            case Type::Kind::Tuple: return all(static_cast<const TupleType *>(type)->elements);
            case Type::Kind::Interface: {
                // only when the interface asks each type for its funct to_text(self) @str
                for (const ast::FunctionDecl *method : interface_methods(static_cast<const InterfaceType *>(type)->decl))
                    if (method->name == "to_text" && method->params.size() == 1 &&
                        function_type(*method).result == types_.str())
                        return true;
                blocker = type;
                return false;
            }
            case Type::Kind::Slice: return can_format(static_cast<const SliceType *>(type)->element, blocker);
            case Type::Kind::Array: return can_format(static_cast<const ArrayType *>(type)->element, blocker);
            case Type::Kind::Struct: {
                if (text_methods_.contains(type)) return true;
                if (const ast::FunctionDecl *method = find_method(type, "to_text");
                    method && method->params.size() == 1 && method->params.front().is_self) {
                    const Instance *instance = generic_extends_.contains(method) ? instantiate_method(*method, type, method->name_location) : nullptr;
                    const Type *result = instance ? instance->type->result : function_type(*method).result;
                    if (result == types_.str()) {
                        text_methods_[type] = StructMethod{.method = method, .instance = instance};
                        return true;
                    }
                }
                const auto &structure = *static_cast<const StructType *>(type);
                // inside a generic instance, the type came from the code that asked for it, which can see it
                const bool in_instance = facts_ != &root_facts_;
                const bool hidden = std::ranges::any_of(structure.fields, [&](const auto &field) { return !field.is_pub; }) &&
                                    !is_in_this_file(structure.decl) && !in_instance;
                if (hidden) {
                    blocker = type;
                    return false;
                }
                return std::ranges::all_of(structure.fields, [&](const auto &field) { return can_format(field.type, blocker); });
            }
            default:
                blocker = type;
                return false;
        }
    }

    std::optional<StructMethod> Checker::text_method(const Type *type) const {
        const auto found = text_methods_.find(type);
        if (found == text_methods_.end()) return std::nullopt;
        return found->second;
    }

    // "x is {x}" where x is a variable: almost always a forgotten f
    void Checker::warn_if_meant_as_format(const ast::StringExpr &literal) {
        const std::string_view text = literal.text;
        for (std::size_t open = text.find('{'); open != std::string_view::npos; open = text.find('{', open + 1)) {
            std::size_t end = open + 1;
            while (end < text.size() && (std::isalnum(static_cast<unsigned char>(text[end])) || text[end] == '_')) ++end;
            const std::string_view name = text.substr(open + 1, end - open - 1);
            const bool closes = end < text.size() && (text[end] == '}' || text[end] == '.' || text[end] == ':');
            if (name.empty() || !closes) continue;

            const Symbol *symbol = scope_->find(name);
            const bool is_value = symbol && (symbol->kind == Symbol::Kind::Variable || symbol->kind == Symbol::Kind::Parameter ||
                                             symbol->kind == Symbol::Kind::Global);
            if (!is_value) continue;

            SourceLocation quote = literal.location;
            quote.length = 0;
            diags_.report(Diagnostic::warning("missing-f", std::format("'{{{}}}' is printed as it is, not filled in", name))
                       .primary(literal.location)
                       .because("only an f-string fills in values; a plain string is just its text")
                       .fix("make it an f-string", {Edit{quote, "f"}}));
            return;
        }
    }

    namespace {
        // Whether value, or minus value when negated, fits in an integer type.
        bool fits(std::uint64_t value, bool negated, const IntegerType &type) {
            if (!type.is_signed) {
                if (negated) return value == 0;
                if (type.bits >= 64) return true;
                return value <= (std::uint64_t{1} << type.bits) - 1;
            }
            if (type.bits > 64) return true;
            const std::uint64_t limit = std::uint64_t{1} << (type.bits - 1); // an i8 goes from -128 to 127
            if (negated) return value <= limit;
            return value < limit;
        }

        // Literals whose type depends on where they're used: 1 can be an i8 or an f64.
        bool takes_type_from_context(const ast::Expr &expr) {
            switch (expr.kind) {
                case ast::Expr::Kind::Integer:
                case ast::Expr::Kind::Float:
                case ast::Expr::Kind::Char:
                case ast::Expr::Kind::Null:
                    return true;
                case ast::Expr::Kind::Unary: {
                    const auto *unary = ast::as<ast::UnaryExpr>(&expr);
                    return unary->op == TokenKind::Minus && unary->operand && takes_type_from_context(*unary->operand);
                }
                default:
                    return false;
            }
        }
    } // namespace

    const Type *Checker::check_integer_literal(const ast::IntegerExpr &literal, const Type *expected, const ast::UnaryExpr *minus) {
        const bool negated = minus != nullptr;
        const SourceLocation written_span = negated ? minus->span : literal.span;
        if (expected && (expected->kind == Type::Kind::Float || expected->kind == Type::Kind::Rune)) return expected;

        const Type *type = types_.builtin("i32"); // the default when the context doesn't say
        const bool has_integer_context = expected && expected->kind == Type::Kind::Integer;
        if (has_integer_context) type = expected;

        const auto value = integer_value(literal.text);
        const auto &integer = static_cast<const IntegerType &>(*type);
        const bool too_big_to_read = !value; // more than 64 bits
        if ((too_big_to_read && integer.bits <= 64) || (value && !fits(*value, negated, integer))) {
            const std::string written = std::format("{}{}", negated ? "-" : "", literal.text);
            auto error = Diagnostic::error("literal-out-of-range",
                                           std::format("{} doesn't fit in '{}'", written, to_string(*type)))
                             .primary(written_span);
            if (!has_integer_context) {
                error.because("a number is an 'i32' unless something says otherwise");
                const auto &span = written_span;
                const SourceLocation start{.file = span.file, .line = span.line, .column = span.column};
                const SourceLocation end{.file = span.file, .line = span.line, .column = span.column + span.length};
                error.suggest("give it a bigger type", {{start, "@i64("}, {end, ")"}});
            } else if (negated && !integer.is_signed) {
                error.because(std::format("'{}' has no negative numbers", to_string(*type)));
            }
            diags_.report(std::move(error));
        }
        return type;
    }

    const Type *Checker::check_char_literal(const ast::CharExpr &literal, const Type *expected) {
        // 'a' can also be a u8 or an i32, as long as the character fits
        if (expected && expected->kind == Type::Kind::Integer) {
            const auto &integer = static_cast<const IntegerType &>(*expected);
            if (fits(char_value(literal.text), false, integer)) return expected;
        }
        return types_.rune();
    }

    const Type *Checker::check_null(const ast::NullExpr &null, const Type *expected) {
        if (expected && (expected->kind == Type::Kind::Pointer || is_error(expected))) return expected;
        if (expected == types_.null_type()) return expected; // the empty part of a ?T

        if (!expected) {
            diags_.report(Diagnostic::error("untyped-null", "can't tell what type 'null' is here")
                              .primary(null.span)
                              .because("null fits any pointer type, so something has to say which")
                              .suggest("give the variable a pointer type, as in var p @*u8 = null"));
            return types_.error();
        }
        diags_.report(Diagnostic::error("type-mismatch",
                                        std::format("'null' is only for pointers and ?types, not '{}'", to_string(*expected)))
                          .primary(null.span)
                          .suggest(std::format("to allow it, make the type @?{}", to_string(*expected))));
        return types_.error();
    }

    const Type *Checker::check_name(const ast::NameExpr &name) {
        for (const auto &arg : name.generic_args)
            if (arg) resolve_type(*arg); // max!<i32>

        if (name.owner) return check_owned_name(name);
        if (name.path.size() > 1) return check_qualified_name(name);

        const std::string_view text = name.path[0];
        bool outside_lambda = false;
        const Symbol *symbol = scope_->find(text, &outside_lambda);

        if (!symbol) {
            auto unknown = Diagnostic::error("unknown-name", std::format("unknown name '{}'", text)).primary(name.location);
            if (const Symbol *close = scope_->closest(text)) {
                // a guess, so a "try:" and not a "fix:"
                unknown.related(close->location, std::format("'{}' is declared here", close->name))
                    .suggest(std::format("did you mean '{}'?", close->name), {{name.location, std::string(close->name)}});
            }
            diags_.report(std::move(unknown));
            return types_.error();
        }

        return value_of(*symbol, name, outside_lambda);
    }

    // @List<Token>::new: a function of a type written out in full
    const Type *Checker::check_owned_name(const ast::NameExpr &name) {
        const Type *owner = resolve_type_once(*name.owner);
        if (is_error(owner)) return owner;
        const std::string_view function = name.path.back();
        if (owner->kind == Type::Kind::Struct && !static_cast<const StructType *>(owner)->type_args.empty())
            return generic_type_path(name, static_cast<const StructType *>(owner)->decl, function);
        return check_type_function(name, owner, function);
    }

    const Type *Checker::check_qualified_name(const ast::NameExpr &name) {
        const auto &path = name.path;

        // Point::origin: a function of a type declared here
        if (const Symbol *owner = scope_->find(path[0])) {
            if (path.size() == 2) return check_type_path(name, *owner, path[1]);
            return types_.error();
        }

        // io::println, and geometry::Vec2::new: from a module this file imports
        const ModuleMember member = find_in_module(path[0], path[1], name.span);
        if (!member.is_module) {
            report_unknown_module(path[0], name.location);
            return types_.error();
        }
        if (!member.symbol) return types_.error();
        if (path.size() == 2) return value_of(*member.symbol, name, false);
        if (path.size() == 3) return check_type_path(name, *member.symbol, path[2]);
        return types_.error();
    }

    // What a name means when it's used as a value
    const Type *Checker::value_of(const Symbol &symbol, const ast::NameExpr &name, bool outside_lambda) {
        const std::string_view text = symbol.name;
        switch (symbol.kind) {
            case Symbol::Kind::Variable:
            case Symbol::Kind::Parameter:
                if (symbol.variable) used_.insert(symbol.variable);
                if (outside_lambda) return capture(symbol, name);
                if (symbol.is_late && !body_.in_typeof) check_late_read(symbol, name);
                if (symbol.variable && !body_.in_typeof) {
                    const std::size_t order = body_.next_order++;
                    body_.locals[symbol.variable].reads.push_back(
                        Body::Read{.order = order, .loop_depth = body_.loop_depth, .in_defer = body_.in_defer, .at = name.location});
                    body_.reads[&name] = {symbol.variable, order};
                }
                if (const auto narrowed = narrowed_.find(&symbol); narrowed != narrowed_.end()) {
                    facts_->narrowed_reads[&name] = narrowed->second;
                    return narrowed->second;
                }
                return symbol.type;
            case Symbol::Kind::Global:
                facts_->declarations[&name] = symbol.decl;
                return global_type(*ast::as<ast::VarDecl>(symbol.decl));
            case Symbol::Kind::Function: {
                const auto *function = ast::as<ast::FunctionDecl>(symbol.decl);
                if (function && !function->generic_params.empty()) return generic_function_value(*function, name);
                facts_->declarations[&name] = symbol.decl;
                return function ? &function_type(*function) : decl_types_.at(symbol.decl);
            }
            case Symbol::Kind::Enum: {
                const EnumType &type = *enum_types_.at(ast::as<ast::EnumDecl>(symbol.decl));
                diags_.report(Diagnostic::error("type-as-value", std::format("'{}' is an enum, not a value", text))
                                  .primary(name.location)
                                  .related(symbol.location, "declared here")
                                  .suggest(std::format("name one of its members, such as {}::{}", text,
                                                       type.members.empty() ? "Member" : type.members.front().name)));
                return types_.error();
            }
            case Symbol::Kind::Alias:
                if (const auto *alias = ast::as<ast::AliasDecl>(symbol.decl); !alias->type) {
                    // print = io::print: what this name means is what the alias's target means
                    const Type *type = alias_value(*alias);
                    // an alias is resolved once, at the top level, so its target is with ordinary code's
                    const auto &top_level = root_facts_.declarations;
                    if (const auto target = top_level.find(alias->target.get()); target != top_level.end())
                        facts_->declarations[&name] = target->second;
                    return type;
                }
                [[fallthrough]];
            case Symbol::Kind::Struct:
            case Symbol::Kind::Interface:
            case Symbol::Kind::TypeParameter:
                diags_.report(Diagnostic::error("type-as-value", std::format("'{}' is a type, not a value", text))
                                  .primary(name.location)
                                  .related(symbol.location, "declared here")
                                  .suggest(std::format("to make one, write @{}(...) or @{} {{ ... }}", text, text)));
                return types_.error();
        }
        return types_.error();
    }

    const Type *Checker::check_unary(const ast::UnaryExpr &unary, const Type *expected) {
        // -128 is checked as one number, so it can be the smallest i8
        if (unary.op == TokenKind::Minus && unary.operand && unary.operand->kind == ast::Expr::Kind::Integer) {
            const Type *type = check_integer_literal(*ast::as<ast::IntegerExpr>(unary.operand.get()), expected, &unary);
            facts_->expression_types[unary.operand.get()] = type;
            return type;
        }

        const Type *operand_expected = unary.op == TokenKind::Amp ? nullptr : expected;
        const Type *operand = check_child(unary.operand, operand_expected);
        if (is_error(operand)) return operand;

        const auto bad = [&](std::string message) {
            diags_.report(Diagnostic::error("bad-operand", std::move(message)).primary(unary.operand->span));
            return types_.error();
        };

        switch (unary.op) {
            case TokenKind::Minus:
                if (!is_number(operand)) return bad(std::format("'-' needs a number, but this is '{}'", to_string(*operand)));
                if (operand->kind == Type::Kind::Integer && !static_cast<const IntegerType *>(operand)->is_signed)
                    return bad(std::format("'{}' has no negative numbers", to_string(*operand)));
                return operand;
            case TokenKind::Bang:
                if (operand != types_.bool_type())
                    return bad(std::format("'!' needs a 'bool', but this is '{}'", to_string(*operand)));
                return operand;
            case TokenKind::Tilde:
                if (!is_integer(operand)) return bad(std::format("'~' needs an integer, but this is '{}'", to_string(*operand)));
                return operand;
            case TokenKind::Star:
                if (operand->kind != Type::Kind::Pointer)
                    return bad(std::format("only a pointer can be followed with '*', but this is '{}'", to_string(*operand)));
                return static_cast<const PointerType *>(operand)->pointee;
            case TokenKind::Amp:
                mark_changed(*unary.operand); // it may be changed through the pointer
                forget_fields(*unary.operand);
                if (!is_assignable(*unary.operand, nullptr) && !ast::as<ast::NameExpr>(unary.operand.get()))
                    return bad("'&' needs something stored in memory, such as a variable or a field");
                return types_.pointer_to(operand);
            default:
                return types_.error();
        }
    }

    namespace {
        bool has_field(const Type *type, std::string_view name) {
            if (type->kind != Type::Kind::Struct) return false;
            return std::ranges::any_of(static_cast<const StructType *>(type)->fields, [&](const auto &field) { return field.name == name; });
        }

        bool is_comparison(TokenKind op) {
            return op == TokenKind::EqEq || op == TokenKind::BangEq || op == TokenKind::Lt || op == TokenKind::LtEq ||
                   op == TokenKind::Gt || op == TokenKind::GtEq;
        }

        // When two different number types meet, the one that can hold more: a float over an
        // integer, then the one with more bits.
        const Type *wider(const Type *a, const Type *b) {
            const bool a_float = a->kind == Type::Kind::Float;
            const bool b_float = b->kind == Type::Kind::Float;
            if (a_float != b_float) return a_float ? a : b;

            const auto bits = [](const Type *type) -> unsigned {
                if (type->kind == Type::Kind::Float) return static_cast<const FloatType *>(type)->bits;
                if (type->kind == Type::Kind::Integer) return static_cast<const IntegerType *>(type)->bits;
                return 32; // rune
            };
            return bits(b) > bits(a) ? b : a;
        }
    } // namespace

    const Type *Checker::check_binary(const ast::BinaryExpr &binary, const Type *expected) {
        const TokenKind op = binary.op;
        const bool logical = op == TokenKind::AmpAmp || op == TokenKind::PipePipe;
        const bool comparison = is_comparison(op);

        if (logical) {
            const auto saved = narrowed_;
            for (const auto *side : {&binary.lhs, &binary.rhs}) {
                const Type *type = check_child(*side, types_.bool_type());
                if (*side && !is_error(type) && type != types_.bool_type())
                    diags_.report(Diagnostic::error("bad-operand", std::format("'{}' needs a 'bool' on each side, but this is '{}'",
                                                                               spelling(op), to_string(*type)))
                                      .primary((*side)->span)
                                      .related(binary.location, "this operator"));
                // the right side only runs when the left was true for &&, false for ||, so in
                // x != null && x > 3 the x on the right is known not to be null
                if (side == &binary.lhs && binary.lhs) {
                    const Narrowing left = narrowing_of(*binary.lhs);
                    narrow(op == TokenKind::AmpAmp ? left.when_true : left.when_false);
                }
            }
            narrowed_ = saved;
            return types_.bool_type();
        }

        // A literal takes the other side's type, so in `x + 1` the 1 becomes whatever x is. The
        // side that isn't a literal is checked first to find that type.
        const Type *operand_expected = !comparison && expected && is_number(expected) ? expected : nullptr;
        const bool lhs_flexible = binary.lhs && takes_type_from_context(*binary.lhs);
        const bool rhs_flexible = binary.rhs && takes_type_from_context(*binary.rhs);
        const Type *lhs = nullptr;
        const Type *rhs = nullptr;
        if (lhs_flexible && !rhs_flexible) {
            rhs = check_child(binary.rhs, operand_expected);
            lhs = check_child(binary.lhs, is_error(rhs) ? operand_expected : rhs);
        } else {
            lhs = check_child(binary.lhs, operand_expected);
            rhs = check_child(binary.rhs, is_error(lhs) ? operand_expected : lhs);
        }

        const Type *result_if_error = comparison ? types_.bool_type() : types_.error();
        if (is_error(lhs) || is_error(rhs)) return result_if_error;

        // == and != work on anything made of things that can be compared, part by part
        const bool equality = op == TokenKind::EqEq || op == TokenKind::BangEq;
        if (equality && lhs == rhs) {
            check_comparable(binary, lhs);
            return types_.bool_type();
        }
        // p.age == 30, where p.age is i32 | str: true when it holds an i32 that is 30
        const auto is_part_of = [](const Type *part, const Type *whole) {
            return whole->kind == Type::Kind::Union && static_cast<const UnionType *>(whole)->index_of(part);
        };
        if (equality && lhs != types_.null_type() && rhs != types_.null_type() && (is_part_of(lhs, rhs) || is_part_of(rhs, lhs))) {
            check_comparable(binary, is_part_of(lhs, rhs) ? rhs : lhs);
            return types_.bool_type();
        }
        // "ann" < "bo": text is ordered byte by byte, so by code point; runes by code point too
        if (comparison && lhs == rhs && (lhs == types_.str() || lhs == types_.rune())) return types_.bool_type();
        // x == null, for an x that can be null
        const auto has_null_part = [&](const Type *maybe) {
            return maybe->kind == Type::Kind::Union && static_cast<const UnionType *>(maybe)->index_of(types_.null_type());
        };
        if (equality && ((lhs == types_.null_type() && has_null_part(rhs)) || (rhs == types_.null_type() && has_null_part(lhs))))
            return types_.bool_type();
        if (equality && !is_number(lhs)) {
            diags_.report(Diagnostic::error("type-mismatch", std::format("can't compare '{}' with '{}'", to_string(*lhs),
                                                                         to_string(*rhs)))
                              .primary(binary.span)
                              .related(binary.location, "this comparison"));
            return types_.bool_type();
        }

        // "a" + "b" joins them into new text
        if (op == TokenKind::Plus && lhs == types_.str() && rhs == types_.str()) return types_.str();

        const bool needs_integers = op == TokenKind::Percent || op == TokenKind::Amp || op == TokenKind::Pipe ||
                                    op == TokenKind::Caret || op == TokenKind::LtLt || op == TokenKind::GtGt;
        for (const auto &[side, type] : {std::pair(binary.lhs.get(), lhs), std::pair(binary.rhs.get(), rhs)}) {
            const bool fine = needs_integers ? is_integer(type) : is_number(type);
            if (fine) continue;
            const std::string_view needs = needs_integers ? "integers" : "numbers";
            diags_.report(Diagnostic::error("bad-operand", std::format("'{}' needs {}, but this is '{}'", spelling(op),
                                                                       needs, to_string(*type)))
                              .primary(side->span)
                              .related(binary.location, "this operator"));
            return result_if_error;
        }

        // a shift's result is the type being shifted; the amount can be any integer
        if (op == TokenKind::LtLt || op == TokenKind::GtGt) return lhs;

        if (lhs != rhs) {
            const Type *common = wider(lhs, rhs);
            if (lhs != common) warn_implicit_conversion(*binary.lhs, lhs, common);
            if (rhs != common) warn_implicit_conversion(*binary.rhs, rhs, common);
            return comparison ? types_.bool_type() : common;
        }
        return comparison ? types_.bool_type() : lhs;
    }

    // The first thing in type that == can't look inside, or null if there's none: a function, or
    // something that manages memory of its own, where comparing its fields would say nothing
    const Type *Checker::incomparable_part(const Type *type) const {
        switch (type->kind) {
            case Type::Kind::Function:
            case Type::Kind::Interface: return type; // two Shapes may hold different types
            case Type::Kind::Struct: {
                if (drop_method(type)) return type;
                for (const auto &field : static_cast<const StructType *>(type)->fields)
                    if (const Type *part = incomparable_part(field.type)) return part;
                return nullptr;
            }
            case Type::Kind::Tuple:
                for (const Type *element : static_cast<const TupleType *>(type)->elements)
                    if (const Type *part = incomparable_part(element)) return part;
                return nullptr;
            case Type::Kind::Union:
                for (const Type *each : static_cast<const UnionType *>(type)->parts)
                    if (const Type *part = incomparable_part(each)) return part;
                return nullptr;
            case Type::Kind::Array: return incomparable_part(static_cast<const ArrayType *>(type)->element);
            case Type::Kind::Slice: return incomparable_part(static_cast<const SliceType *>(type)->element);
            default: return nullptr;
        }
    }

    void Checker::check_comparable(const ast::BinaryExpr &binary, const Type *type) {
        const Type *part = incomparable_part(type);
        if (!part) return;
        auto error = Diagnostic::error("cant-compare", std::format("two '{}' can't be compared with {}", to_string(*type), spelling(binary.op)))
                         .primary(binary.location);
        if (part->kind == Type::Kind::Interface) {
            error.because(std::format("a '{}' can hold any type that is one, and two of them may not hold the same type", to_string(*part)));
        } else if (part->kind == Type::Kind::Function) {
            error.because(part == type ? "functions can't be compared" : std::format("it holds '{}', and functions can't be compared", to_string(*part)));
        } else if (part != type) {
            error.because(std::format("it holds '{}', which looks after memory of its own, so == can't tell what that holds", to_string(*part)));
        } else {
            error.because(std::format("'{}' looks after memory of its own, so == can't tell what it holds", to_string(*part)));
            const std::string lhs = place_text(*binary.lhs);
            const std::string rhs = place_text(*binary.rhs);
            if (find_method(type, "all"))
                error.suggest(std::format("compare what they hold, with {}.all() {} {}.all()", lhs.empty() ? "a" : lhs, spelling(binary.op),
                                          rhs.empty() ? "b" : rhs));
        }
        diags_.report(std::move(error));
    }

    const Type *Checker::check_call(const ast::CallExpr &call, const Type *expected) {
        // p.move(1, 2) calls a method; anything else is a value that should be a function
        const Type *callee = nullptr;
        if (const auto *member = ast::as<ast::MemberExpr>(call.callee.get())) {
            const Type *object = check_child(member->object);
            const Type *owner = object->kind == Type::Kind::Pointer ? static_cast<const PointerType *>(object)->pointee : object;
            if (member->member == "drop" && needs_drop(owner)) {
                diags_.report(Diagnostic::error("drop-by-hand", "drop runs by itself, at the end of the value's block")
                                  .primary(member->member_location)
                                  .because("calling it here as well would free the same memory twice")
                                  .suggest("to drop it sooner, put it in a smaller { } block"));
                return types_.error();
            }
            // any value can be copied, so generic code can copy a T whatever it turns out to be
            if (member->member == "copy" && call.args.empty() && !find_method(owner, "copy") && !has_field(owner, "copy")) {
                if (const Type *part = uncopyable_part(owner, member->member_location)) {
                    const std::string holds = part == owner ? "" : std::format(", as it holds a '{}'", to_string(*part));
                    diags_.report(Diagnostic::error("cant-copy", std::format("a '{}' can't be copied{}", to_string(*owner), holds))
                                      .primary(member->member_location)
                                      .because(std::format("'{}' has its own drop, so a copy would close or free the same thing twice", to_string(*part)))
                                      .suggest(std::format("give '{}' a funct copy(self) that knows how, or pass a pointer to it", to_string(*part))));
                    return types_.error();
                }
                facts_->builtin_copies.insert(&call);
                facts_->expression_types[member] = types_.function({}, owner);
                return owner;
            }
            if (const ast::FunctionDecl *method = find_method(owner, member->member)) {
                facts_->methods_called[&call] = method;
                return check_method_call(call, *member, object, *method);
            }
            if (owner->kind == Type::Kind::Union)
                if (const Type *result = check_union_method_call(call, *member, object, static_cast<const UnionType &>(*owner)))
                    return result;
            if (owner->kind == Type::Kind::Interface) return check_interface_call(call, *member, static_cast<const InterfaceType &>(*owner));
            callee = member_type(*member, object); // a field that holds a function
            facts_->expression_types[member] = callee;
        } else {
            // max(3, 9) may leave out max's types: they're worked out from the arguments
            const auto *callee_name = ast::as<ast::NameExpr>(call.callee.get());
            calling_ = callee_name;
            callee = check_child(call.callee);
            calling_ = nullptr;
            if (const ast::FunctionDecl *generic = std::exchange(generic_callee_, nullptr))
                return check_generic_call(call, *callee_name, *generic, expected);
        }

        if (is_error(callee)) {
            // still check what's inside them; expecting the error type keeps {...} from complaining too
            for (const auto &arg : call.args) check_child(arg, types_.error());
            return types_.error();
        }
        if (callee->kind != Type::Kind::Function) {
            diags_.report(Diagnostic::error("not-callable", std::format("this is '{}', not a function", to_string(*callee)))
                              .primary(call.callee->span));
            for (const auto &arg : call.args) check_child(arg);
            return types_.error();
        }

        // for "'add' is declared here" when the count is wrong
        std::optional<SourceLocation> declared_at;
        const ast::FunctionDecl *declared = nullptr;
        if (const auto *name = ast::as<ast::NameExpr>(call.callee.get()); name && name->path.size() == 1) {
            const Symbol *symbol = scope_->find(name->path[0]);
            if (symbol && symbol->kind == Symbol::Kind::Function) {
                declared_at = symbol->location;
                declared = ast::as<ast::FunctionDecl>(symbol->decl);
            }
        }

        const auto *function = static_cast<const FunctionType *>(callee);
        check_arguments(call, *function, 0, declared_at);
        if (declared && !declared->body) check_c_callbacks(call, *function);
        return function->result;
    }

    // A C function calls a callback as a plain function, with nowhere to keep what a lambda took
    void Checker::check_c_callbacks(const ast::CallExpr &call, const FunctionType &function) {
        for (std::size_t i = 0; i < call.args.size() && i < function.params.size(); ++i) {
            if (function.params[i]->kind != Type::Kind::Function || !call.args[i]) continue;
            const ast::Expr &arg = *call.args[i];
            if (const auto *name = ast::as<ast::NameExpr>(&arg)) {
                const auto decl = facts_->declarations.find(name);
                if ((decl != facts_->declarations.end() && decl->second->kind == ast::Decl::Kind::Function) ||
                    facts_->instances_called.contains(name))
                    continue;
            }
            if (const auto *lambda = ast::as<ast::LambdaExpr>(&arg)) {
                const auto &taken = facts_->captures[lambda];
                if (taken.empty()) continue;
                diags_.report(Diagnostic::error("c-callback", "a C function can't be given a lambda that takes things from around it")
                                  .primary(arg.span)
                                  .because(std::format("C calls it as a plain function, with nowhere to keep '{}'", taken.front().name)));
                continue;
            }
            diags_.report(Diagnostic::error("c-callback", "a C function can only be given a function by its name, or a lambda")
                              .primary(arg.span)
                              .because("C calls it as a plain function, and this one may have taken things from around it"));
        }
    }

    void Checker::report_argument_count(const ast::CallExpr &call, const FunctionType &function, std::size_t first_param,
                                        std::optional<SourceLocation> declared_at) {
        const std::size_t variadic = function.is_variadic ? 1 : 0;
        const std::size_t fixed = function.params.size() - first_param - variadic;
        const bool takes_more = function.is_variadic || function.is_c_variadic;
        const bool too_few = call.args.size() < fixed;
        const bool too_many = call.args.size() > fixed && !takes_more;
        if (!too_few && !too_many) return;

        const std::string_view at_least = takes_more ? "at least " : "";
        const std::string_view plural = fixed == 1 ? "" : "s";
        auto error = Diagnostic::error("argument-count", std::format("this takes {}{} argument{}, but got {}", at_least,
                                                                     fixed, plural, call.args.size()))
                         .primary(call.span);
        if (declared_at) error.related(*declared_at, "declared here");
        diags_.report(std::move(error));
    }

    void Checker::check_arguments(const ast::CallExpr &call, const FunctionType &function, std::size_t first_param,
                                  std::optional<SourceLocation> declared_at) {
        report_argument_count(call, function, first_param, declared_at);
        const std::size_t fixed = function.params.size() - first_param - (function.is_variadic ? 1 : 0);

        for (std::size_t i = 0; i < call.args.size(); ++i) {
            const Type *wanted = nullptr;
            if (i < fixed) wanted = function.params[first_param + i];
            else if (function.is_variadic) wanted = static_cast<const SliceType *>(function.params.back())->element;
            // C's ... takes anything; a literal there gets its default type

            const Type *found = check_child(call.args[i], wanted);
            if (wanted && call.args[i]) require(*call.args[i], found, wanted);
        }
    }

    const Type *Checker::check_member(const ast::MemberExpr &member) {
        const Type *type = member_type(member, check_child(member.object));
        // p.name where p.name was checked: it's what the check said
        if (const Symbol *field = is_error(type) ? nullptr : field_place(member)) {
            if (const auto narrowed = narrowed_.find(field); narrowed != narrowed_.end()) {
                facts_->narrowed_fields[&member] = narrowed->second;
                return narrowed->second;
            }
        }
        return type;
    }

    // ---- members ----------------------------------------------------------------------------

    void Checker::register_method(const Type *owner, const ast::FunctionDecl &function) {
        if (is_error(owner)) return; // generics and unknown types: already reported or still to come

        // a method can't share its name with a field, or p.x would mean two things
        if (owner->kind == Type::Kind::Struct) {
            for (const auto &field : static_cast<const StructType *>(owner)->fields) {
                if (field.name != function.name) continue;
                diags_.report(Diagnostic::error("duplicate-name", std::format("'{}' already has a field '{}'",
                                                                              to_string(*owner), field.name))
                                  .primary(function.name_location, "a method with the same name")
                                  .related(field.location, "the field"));
                return;
            }
        }

        // extend blocks for the same type share their names, even when they're far apart
        if (const ast::FunctionDecl *earlier = find_method(owner, function.name)) {
            diags_.report(Diagnostic::error("duplicate-name", std::format("'{}' already has a function '{}'",
                                                                          to_string(*owner), function.name))
                              .primary(function.name_location, "declared again here")
                              .related(earlier->name_location, "first declared here"));
            return;
        }
        if (generic_extends_.contains(&function)) generic_methods_[&static_cast<const StructType *>(owner)->decl].push_back(&function);
        else methods_[owner].push_back(&function);
        if (function.name == "drop") check_drop_method(function, owner);
    }

    // extend Pair<A, B>: A and B stand for whatever types a Pair holds, in the header and in
    // every method
    void Checker::declare_extend(const ast::ExtendDecl &extend) {
        Scope generics(scope_);
        Scope *outer = scope_;
        scope_ = &generics;
        declare_generic_params(generics, extend.generic_params);
        // extend Map<K, V> where struct Map<K: Key, V>: K is a Key in here too, without saying so again
        const auto *named = ast::as<ast::NamedType>(extend.type.get());
        const Symbol *symbol = named && named->path.size() == 1 && !extend.generic_params.empty() ? scope_->find(named->path[0]) : nullptr;
        if (symbol && symbol->kind == Symbol::Kind::Struct) {
            const auto &structure = *ast::as<ast::StructDecl>(symbol->decl);
            for (std::size_t i = 0; i < extend.generic_params.size() && i < structure.generic_params.size(); ++i) {
                const auto own = bounds_.find(&structure.generic_params[i]);
                if (own == bounds_.end()) continue;
                auto &bounds = bounds_[&extend.generic_params[i]];
                for (const ast::InterfaceDecl *interface : own->second)
                    if (std::ranges::find(bounds, interface) == bounds.end()) bounds.push_back(interface);
            }
        }

        const Type *self_type = extend.type ? resolve_type(*extend.type) : types_.error();
        if (!extend.generic_params.empty() && !is_error(self_type) && self_type->kind != Type::Kind::Struct) {
            diags_.report(Diagnostic::error("not-generic", std::format("'{}' has no types of its own to name", to_string(*self_type)))
                              .primary(extend.type->location)
                              .because("only a generic struct, such as struct Pair<A, B>, can be extended with <...>"));
            self_type = types_.error();
        }
        for (const auto &function : extend.functions) {
            if (!function) continue;
            if (!extend.generic_params.empty()) generic_extends_[function.get()] = &extend;
            resolve_signature(*function, self_type);
            register_method(self_type, *function);
        }
        scope_ = outer;
    }

    const ast::FunctionDecl *Checker::find_method(const Type *owner, std::string_view name) const {
        if (const auto found = methods_.find(owner); found != methods_.end())
            for (const ast::FunctionDecl *method : found->second)
                if (method->name == name) return method;

        // a Pair<i32, f64> has what extend Pair<A, B> gives every Pair
        if (owner->kind != Type::Kind::Struct) return nullptr;
        const auto generic = generic_methods_.find(&static_cast<const StructType *>(owner)->decl);
        if (generic == generic_methods_.end()) return nullptr;
        for (const ast::FunctionDecl *method : generic->second)
            if (method->name == name) return method;
        return nullptr;
    }

    std::vector<const ast::GenericParam *> Checker::all_generic_params(const ast::FunctionDecl &function) const {
        std::vector<const ast::GenericParam *> params;
        if (const auto extend = generic_extends_.find(&function); extend != generic_extends_.end())
            for (const auto &param : extend->second->generic_params) params.push_back(&param);
        for (const auto &param : function.generic_params) params.push_back(&param);
        return params;
    }

    bool Checker::is_generic(const ast::FunctionDecl &function) const {
        return !function.generic_params.empty() || generic_extends_.contains(&function);
    }

    // T: Shape for each of the function's types, its struct's first if it's a method
    bool Checker::check_function_bounds(const ast::FunctionDecl &function, std::string_view owner, const std::vector<const Type *> &args,
                                        SourceLocation at) {
        std::size_t first = 0;
        bool met = true;
        if (const auto extend = generic_extends_.find(&function); extend != generic_extends_.end()) {
            met = check_bounds(extend->second->generic_params, owner, args, at);
            first = extend->second->generic_params.size();
        }
        return check_bounds(function.generic_params, owner, args, at, first) && met;
    }

    const ast::StructDecl *Checker::owner_struct(const ast::FunctionDecl &method) const {
        const auto extend = generic_extends_.find(&method);
        if (extend == generic_extends_.end()) return nullptr;
        const auto *named = ast::as<ast::NamedType>(extend->second->type.get());
        const auto found = named ? facts_for(nullptr).written_types.find(named) : facts_for(nullptr).written_types.end();
        if (found == facts_for(nullptr).written_types.end() || found->second->kind != Type::Kind::Struct) return nullptr;
        return &static_cast<const StructType *>(found->second)->decl;
    }

    // p.swap() on a Pair<i32, f64>: swap made with A as i32 and B as f64
    const Instance *Checker::instantiate_method(const ast::FunctionDecl &method, const Type *owner, SourceLocation at) {
        const auto &args = static_cast<const StructType *>(owner)->type_args;
        return instantiate(method, args, at);
    }

    void Checker::instantiate_drops() {
        // a drop can use more types, each with its own drop, so this goes on until none are new
        for (std::size_t i = 0; i < struct_instances_.size(); ++i) {
            const StructType *type = struct_instances_[i];
            const ast::FunctionDecl *drop = drop_method(type);
            if (!drop || !generic_extends_.contains(drop)) continue;
            if (const Instance *instance = instantiate_method(*drop, type, drop->name_location)) drop_instances_[type] = instance;
        }
    }

    const Instance *Checker::drop_instance(const Type *type) const {
        const auto found = drop_instances_.find(type);
        return found != drop_instances_.end() ? found->second : nullptr;
    }

    const Instance *Checker::method_instance(const ast::CallExpr &call, const Instance *in) const {
        const auto &instances = facts_for(in).method_instances;
        const auto found = instances.find(&call);
        return found != instances.end() ? found->second : nullptr;
    }

    namespace {
        bool has_self(const ast::FunctionDecl &function) {
            return !function.params.empty() && function.params.front().is_self;
        }

        bool has_len(const Type *type) {
            return type->kind == Type::Kind::Slice || type->kind == Type::Kind::Array || type->kind == Type::Kind::Str;
        }
    } // namespace

    // p.x, nums.len, and p.sum without the call, which is an error
    const Type *Checker::member_type(const ast::MemberExpr &member, const Type *object) {
        if (is_error(object)) return object;

        // p.x works the same when p is a pointer to the struct
        const Type *owner = object->kind == Type::Kind::Pointer ? static_cast<const PointerType *>(object)->pointee : object;

        if (const auto position = ast::tuple_position(member)) {
            if (owner->kind != Type::Kind::Tuple) {
                diags_.report(Diagnostic::error("not-a-tuple", std::format("'{}' isn't a tuple, so it has no .{}",
                                                                           to_string(*owner), member.member))
                                  .primary(member.member_location)
                                  .because("only tuples have parts by position"));
                return types_.error();
            }
            const auto &elements = static_cast<const TupleType *>(owner)->elements;
            if (*position >= elements.size()) {
                diags_.report(Diagnostic::error("no-part", std::format("'{}' has no .{}", to_string(*owner), member.member))
                                  .primary(member.member_location)
                                  .because(elements.size() == 1 ? std::string("it has one part, .0")
                                                                : std::format("it has {} parts, .0 to .{}", elements.size(), elements.size() - 1)));
                return types_.error();
            }
            return elements[*position];
        }

        if (owner->kind == Type::Kind::Struct) {
            const auto &structure = static_cast<const StructType &>(*owner);
            for (const auto &field : structure.fields) {
                if (field.name != member.member) continue;
                if (!field.is_pub && !is_in_this_file(structure.decl)) {
                    diags_.report(Diagnostic::error("private-field", std::format("'{}' isn't pub, so only {} can use it",
                                                                                 field.name, structure.decl.name_location.file))
                                      .primary(member.member_location)
                                      .because(std::format("the field is declared without pub at {}:{}",
                                                           field.location.file, field.location.line)));
                }
                return field.type;
            }
        }

        if (member.member == "len" && has_len(owner)) return types_.builtin("u64");
        if (member.member == "ptr" && owner->kind == Type::Kind::Str) return types_.pointer_to(types_.builtin("u8"));
        if (member.member == "ptr" && owner->kind == Type::Kind::Slice)
            return types_.pointer_to(static_cast<const SliceType *>(owner)->element);

        if (const ast::FunctionDecl *method = find_method(owner, member.member)) {
            auto error = Diagnostic::error("method-not-called", std::format("'{}' is a function, so it needs to be called",
                                                                            member.member))
                             .primary(member.span)
                             .related(method->name_location, "declared here")
                             .because("a method can't be used as a value yet; wrap it in a lambda to pass it on");
            const auto &span = member.span;
            if (span.length > 0 && method->params.size() == 1 && has_self(*method)) {
                const SourceLocation end{.file = span.file, .line = span.line, .column = span.column + span.length};
                error.fix("call it", {{end, "()"}});
            }
            diags_.report(std::move(error));
            return types_.error();
        }

        report_unknown_member(member, owner);
        return types_.error();
    }

    void Checker::report_unknown_member(const ast::MemberExpr &member, const Type *owner) {
        if (owner->kind == Type::Kind::Union && report_member_of_union(member, static_cast<const UnionType &>(*owner))) return;
        auto error = Diagnostic::error("unknown-member", std::format("'{}' has no field or function '{}'", to_string(*owner),
                                                                     member.member))
                         .primary(member.member_location);

        // the closest of everything it does have
        struct Candidate {
            std::string_view name;
            SourceLocation location;
        };
        std::vector<Candidate> candidates;
        if (owner->kind == Type::Kind::Struct)
            for (const auto &field : static_cast<const StructType *>(owner)->fields)
                candidates.push_back({field.name, field.location});
        if (const auto methods = methods_.find(owner); methods != methods_.end())
            for (const ast::FunctionDecl *method : methods->second)
                candidates.push_back({method->name, method->name_location});
        if (has_len(owner)) candidates.push_back({"len", {}});
        if (owner->kind == Type::Kind::Str || owner->kind == Type::Kind::Slice) candidates.push_back({"ptr", {}});

        const Candidate *closest = nullptr;
        std::size_t best = max_typo_distance(member.member) + 1;
        for (const auto &candidate : candidates) {
            const std::size_t distance = edit_distance(member.member, candidate.name);
            if (distance < best) {
                best = distance;
                closest = &candidate;
            }
        }
        if (closest) {
            if (closest->location.line != 0) error.related(closest->location, std::format("'{}' is declared here", closest->name));
            error.suggest(std::format("did you mean '{}'?", closest->name), {{member.member_location, std::string(closest->name)}});
        } else if (candidates.empty() && owner->kind != Type::Kind::Union) {
            error.because(std::format("'{}' has no fields or functions at all", to_string(*owner)));
        }
        diags_.report(std::move(error));
    }

    // s.radius on a Circle | Rect: the parts that have it, and how to get to one. False if none has it.
    // p.name or self.first.name, when it's that simple to say; empty otherwise
    std::string Checker::place_text(const ast::Expr &expr) {
        std::string path;
        for (const ast::Expr *part = &expr; part;) {
            if (const auto *member = ast::as<ast::MemberExpr>(part)) {
                path = "." + std::string(member->member) + path;
                part = member->object.get();
            } else if (const auto *index = ast::as<ast::IndexExpr>(part)) {
                // args[1] or row[i]; anything longer inside the [] isn't worth spelling out
                const auto *number = ast::as<ast::IntegerExpr>(index->index.get());
                const auto *name = ast::as<ast::NameExpr>(index->index.get());
                if (number) path = std::format("[{}]", number->text) + path;
                else if (name && name->path.size() == 1) path = std::format("[{}]", name->path[0]) + path;
                else return "";
                part = index->object.get();
            } else if (const auto *name = ast::as<ast::NameExpr>(part); name && name->path.size() == 1) {
                return std::string(name->path[0]) + path;
            } else {
                break;
            }
        }
        return "";
    }

    bool Checker::report_member_of_union(const ast::MemberExpr &member, const UnionType &owner) {
        std::vector<std::string> having;
        for (const Type *part : owner.parts) {
            bool has = member.member == "len" && has_len(part);
            if (part->kind == Type::Kind::Struct)
                for (const auto &field : static_cast<const StructType *>(part)->fields) has = has || field.name == member.member;
            if (const auto methods = methods_.find(part); methods != methods_.end())
                for (const ast::FunctionDecl *method : methods->second) has = has || method->name == member.member;
            if (has) having.push_back(to_string(*part));
        }
        if (having.empty()) return false;

        const std::string place = place_text(*member.object);
        const std::string what = place.empty() ? "it" : place;
        std::string list;
        for (std::size_t i = 0; i < having.size(); ++i) {
            if (i > 0) list += i + 1 == having.size() ? " and " : ", ";
            list += having[i];
        }
        std::string why = having.size() == 1 ? std::format("only {} has it", list) : std::format("{} have it, but not the rest", list);
        if (having.size() == owner.parts.size()) why = "every part has it, but each keeps it in its own place, so the part has to be known first";
        const bool optional = owner.parts.size() == 2 && std::ranges::contains(owner.parts, types_.null_type());
        if (optional) why = "it might be null";
        const std::string check = optional ? std::format("if {} != null", what) : std::format("if {} is {}, or switch on it", what, having.front());
        diags_.report(Diagnostic::error("not-narrowed", std::format("'{}' might not have '{}'", to_string(owner), member.member))
                          .primary(member.member_location)
                          .because(why)
                          .suggest(std::format("check it first with {}", check)));
        return true;
    }

    const Type *Checker::check_method_call(const ast::CallExpr &call, const ast::MemberExpr &member, const Type *object,
                                           const ast::FunctionDecl &method) {
        auto *function = &function_type(method);
        const Type *owner = object->kind == Type::Kind::Pointer ? static_cast<const PointerType *>(object)->pointee : object;
        check_method_is_visible(method, member.member_location);
        if (!method.generic_params.empty() && has_self(method)) return check_generic_method_call(call, member, object, method);
        if (generic_extends_.contains(&method)) {
            const Instance *instance = instantiate_method(method, owner, member.member_location);
            if (!instance) {
                for (const auto &arg : call.args) check_child(arg);
                return types_.error();
            }
            facts_->method_instances[&call] = instance;
            function = instance->type;
        }
        facts_->expression_types[&member] = function;

        // Point::origin() belongs to the type: there's no value for self
        if (!has_self(method)) {
            const std::string path = std::format("{}::{}", to_string(*owner), method.name);
            auto error = Diagnostic::error("static-on-value", std::format("'{}' belongs to '{}' itself, not to a value",
                                                                          method.name, to_string(*owner)))
                             .primary(member.span)
                             .related(method.name_location, "it has no self");
            if (member.span.length > 0) error.fix(std::format("call it as {}()", path), {{member.span, path}});
            diags_.report(std::move(error));
            check_arguments(call, *function, 0, method.name_location);
            return function->result;
        }

        if (method.params.front().by_reference && object->kind != Type::Kind::Pointer) check_self_can_change(member, method);
        check_arguments(call, *function, 1, method.name_location);
        return function->result;
    }

    // xs.map(funct(x) = x * 2): the method's own types are worked out from the arguments, as a
    // generic function's are, after its struct's, which the value already has
    const Type *Checker::check_generic_method_call(const ast::CallExpr &call, const ast::MemberExpr &member, const Type *object,
                                                   const ast::FunctionDecl &method) {
        const Type *owner = object->kind == Type::Kind::Pointer ? static_cast<const PointerType *>(object)->pointee : object;
        const auto &generic = function_type(method);
        const auto generic_params = all_generic_params(method);
        std::vector<const Type *> args(generic_params.size(), nullptr);
        if (generic_extends_.contains(&method)) {
            const auto &own = static_cast<const StructType *>(owner)->type_args;
            std::copy(own.begin(), own.end(), args.begin());
        }
        if (has_self(method)) report_argument_count(call, generic, 1, method.name_location);

        const std::vector<const Type *> found = infer_type_args(call, generic, has_self(method) ? 1 : 0, args);
        if (std::ranges::any_of(found, [&](const Type *type) { return type && is_error(type); })) return types_.error();
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (args[i]) continue;
            diags_.report(Diagnostic::error("cant-infer", std::format("can't work out '{}' for '{}'", generic_params[i]->name, method.name))
                              .primary(member.member_location)
                              .because(std::format("none of the arguments say what '{}' is", generic_params[i]->name)));
            return types_.error();
        }
        if (!check_function_bounds(method, method.name, args, member.member_location)) return types_.error();
        const Instance *instance = instantiate(method, args, member.member_location);
        if (!instance) return types_.error();
        facts_->method_instances[&call] = instance;
        facts_->expression_types[&member] = instance->type;

        if (has_self(method) && method.params.front().by_reference && object->kind != Type::Kind::Pointer) check_self_can_change(member, method);
        for (std::size_t i = 0; i < call.args.size(); ++i) {
            const std::size_t param = i + 1;
            if (param < instance->type->params.size() && call.args[i]) require(*call.args[i], found[i], instance->type->params[param]);
        }
        return instance->type->result;
    }

    // s.area() on a Circle | Rect, when each has an area(self) with the same parameters and result:
    // the one for the part s holds is called. Null when a part doesn't have it, which is reported
    // as for any member a union might not have.
    const Type *Checker::check_union_method_call(const ast::CallExpr &call, const ast::MemberExpr &member, const Type *object,
                                                 const UnionType &owner) {
        std::vector<PartMethod> parts;
        for (const Type *part : owner.parts) {
            const ast::FunctionDecl *method = find_method(part, member.member);
            if (!method || !has_self(*method) || !method->generic_params.empty()) return nullptr;
            const Instance *instance = generic_extends_.contains(method) ? instantiate_method(*method, part, member.member_location) : nullptr;
            if (generic_extends_.contains(method) && !instance) return types_.error();
            const auto *type = instance ? instance->type : &function_type(*method);
            parts.push_back(PartMethod{.method = method, .instance = instance, .type = type});
        }

        const PartMethod &first = parts.front();
        const auto *name = ast::as<ast::NameExpr>(member.object.get());
        const std::string what = name ? std::string(name->path.back()) : "it";
        for (const PartMethod &part : parts) {
            const bool same = part.type->result == first.type->result && part.type->params.size() == first.type->params.size() &&
                              std::equal(part.type->params.begin() + 1, part.type->params.end(), first.type->params.begin() + 1);
            if (same) continue;
            diags_.report(Diagnostic::error("parts-differ", std::format("each part of '{}' has its own '{}', but they don't match",
                                                                        to_string(owner), member.member))
                              .primary(member.member_location)
                              .related(first.method->name_location, "this one")
                              .related(part.method->name_location, "and this one")
                              .because("to call it on any of them, they need the same parameters and result")
                              .suggest(std::format("check which it is first with if {} is {}, or switch on it",
                                                   what, to_string(*owner.parts.front()))));
            for (const auto &arg : call.args) check_child(arg);
            return types_.error();
        }

        for (const PartMethod &part : parts) check_method_is_visible(*part.method, member.member_location);
        const bool changes = std::ranges::any_of(parts, [](const PartMethod &part) { return part.method->params.front().by_reference; });
        if (changes && object->kind != Type::Kind::Pointer) check_self_can_change(member, *first.method);
        facts_->union_calls[&call] = parts;
        facts_->expression_types[&member] = first.type;
        check_arguments(call, *first.type, 1, first.method->name_location);
        return first.type->result;
    }

    const std::vector<PartMethod> *Checker::union_call(const ast::CallExpr &call, const Instance *in) const {
        const auto &calls = facts_for(in).union_calls;
        const auto found = calls.find(&call);
        return found != calls.end() ? &found->second : nullptr;
    }

    const ast::StructDecl::Field *Checker::const_field_in(const ast::Expr &place, const StructType **owner) const {
        if (const auto *member = ast::as<ast::MemberExpr>(&place); member && member->object) {
            const Type *type = checked_type(*member->object);
            const bool through_pointer = type->kind == Type::Kind::Pointer;
            if (through_pointer) type = static_cast<const PointerType *>(type)->pointee;
            if (type->kind == Type::Kind::Struct) {
                const auto *structure = static_cast<const StructType *>(type);
                for (const auto &field : structure->decl.fields) {
                    if (field.name != member->member || !field.is_const) continue;
                    *owner = structure;
                    return &field;
                }
            }
            // what a pointer points to isn't part of the value holding the pointer
            return through_pointer ? nullptr : const_field_in(*member->object, owner);
        }
        if (const auto *index = ast::as<ast::IndexExpr>(&place); index && index->object) {
            const Type::Kind kind = checked_type(*index->object)->kind;
            if (kind == Type::Kind::Pointer || kind == Type::Kind::Slice) return nullptr;
            return const_field_in(*index->object, owner);
        }
        return nullptr;
    }

    bool Checker::report_const_field(const ast::Expr &place, std::string_view what_changes) {
        const StructType *owner = nullptr;
        const ast::StructDecl::Field *field = const_field_in(place, &owner);
        if (!field) return false;
        diags_.report(Diagnostic::error("const-field", std::format("'{}' is a const field, so {} can't change it", field->name, what_changes))
                          .primary(place.span)
                          .related(field->location, "made const here")
                          .because(std::format("a const field is given when the {} is made, and never changes after", owner->decl.name))
                          .suggest(std::format("make a new {} with the value wanted, or remove const from the field", owner->decl.name)));
        return true;
    }

    // a.move(1, 2), with move(&self, ...), changes a: so a must be a place that can change
    void Checker::check_self_can_change(const ast::MemberExpr &member, const ast::FunctionDecl &method) {
        const Symbol *constant = nullptr;
        mark_changed(*member.object);
        if (member.object) forget_fields(*member.object);
        if (report_const_field(*member.object, std::format("'{}'", method.name))) return;
        if (is_assignable(*member.object, &constant)) return;

        const SourceLocation self = method.params.front().location;
        if (constant) {
            auto error = Diagnostic::error("assign-to-const", std::format("'{}' can't change, but '{}' changes it",
                                                                          constant->name, method.name))
                             .primary(member.object->span)
                             .related(self, "&self: it changes the value it's called on");
            explain_constant(error, *constant);
            diags_.report(std::move(error));
            return;
        }
        diags_.report(Diagnostic::error("not-assignable", std::format("'{}' changes the value it's called on, so that "
                                                                      "value has to be stored somewhere",
                                                                      method.name))
                          .primary(member.object->span, "a value with nowhere to keep the change")
                          .related(self, "&self: it changes the value")
                          .suggest("put it in a variable first, then call the method on that"));
    }

    // Point::origin and Point::sum: a function in the type's extend blocks
    const Type *Checker::check_type_path(const ast::NameExpr &name, const Symbol &owner, std::string_view function) {
        const Type *type = nullptr;
        switch (owner.kind) {
            case Symbol::Kind::Struct: {
                const auto *decl = ast::as<ast::StructDecl>(owner.decl);
                if (!decl->generic_params.empty()) return generic_type_path(name, *decl, function);
                type = struct_types_.at(decl);
                break;
            }
            case Symbol::Kind::Alias: {
                const auto *alias = ast::as<ast::AliasDecl>(owner.decl);
                if (!alias->type) return types_.error(); // an alias of a module, which come with imports
                type = alias_type(*alias);
                if (const auto generic = generic_aliases_.find(alias); generic != generic_aliases_.end())
                    return generic_type_path(name, *generic->second, function);
                break;
            }
            case Symbol::Kind::Enum: {
                const EnumType *enumeration = enum_types_.at(ast::as<ast::EnumDecl>(owner.decl));
                if (const auto *member = enumeration->find(function)) {
                    facts_->enum_values[&name] = member->value;
                    return enumeration;
                }
                if (!find_method(enumeration, function)) {
                    report_unknown_enum_member(*enumeration, function, name.span);
                    return types_.error();
                }
                type = enumeration;
                break;
            }
            case Symbol::Kind::Interface:
            case Symbol::Kind::TypeParameter:
                return types_.error(); // come with generics
            case Symbol::Kind::Variable:
            case Symbol::Kind::Parameter:
            case Symbol::Kind::Global:
            case Symbol::Kind::Function: {
                // x::y where x is a value: most likely x.y was meant
                auto error = Diagnostic::error("not-a-type", std::format("'{}' isn't a type, so it has nothing to name "
                                                                         "with '::'",
                                                                         owner.name))
                                 .primary(name.span)
                                 .related(owner.location, "declared here");
                if (owner.kind != Symbol::Kind::Function)
                    error.suggest("use '.' for a field or method", {{name.span, std::format("{}.{}", owner.name, function)}});
                diags_.report(std::move(error));
                return types_.error();
            }
        }
        if (is_error(type)) return type;
        return check_type_function(name, type, function);
    }

    const Type *Checker::check_type_function(const ast::NameExpr &name, const Type *type, std::string_view function) {
        if (const ast::FunctionDecl *method = find_method(type, function)) {
            check_method_is_visible(*method, name.span);
            facts_->declarations[&name] = method;
            return &function_type(*method);
        }

        auto error = Diagnostic::error("unknown-member", std::format("'{}' has no function '{}'", to_string(*type), function))
                         .primary(name.span);
        bool is_field = false;
        if (type->kind == Type::Kind::Struct)
            for (const auto &field : static_cast<const StructType *>(type)->fields)
                if (field.name == function) is_field = true;
        if (is_field) {
            error.because(std::format("'{}' is a field, and fields belong to values, as in p.{}", function, function));
        } else if (const auto methods = methods_.find(type); methods != methods_.end()) {
            const ast::FunctionDecl *closest = nullptr;
            std::size_t best = max_typo_distance(function) + 1;
            for (const ast::FunctionDecl *method : methods->second) {
                const std::size_t distance = edit_distance(function, method->name);
                if (distance < best) {
                    best = distance;
                    closest = method;
                }
            }
            if (closest) {
                error.related(closest->name_location, std::format("'{}' is declared here", closest->name));
                std::string replaced;
                for (std::size_t i = 0; i + 1 < name.path.size(); ++i) replaced += std::string(name.path[i]) + "::";
                // @List<i32>::nw keeps its written type, so only the name is offered
                if (name.owner) error.suggest(std::format("did you mean '{}'?", closest->name));
                else error.suggest(std::format("did you mean '{}'?", closest->name), {{name.span, replaced + std::string(closest->name)}});
            }
        }
        diags_.report(std::move(error));
        return types_.error();
    }

    // A struct with a field this file can't see can only be built in its own file; elsewhere it's
    // made through a function that file provides, so the hidden field can't be set to anything.
    void Checker::check_can_build(const StructType &type, SourceLocation at) {
        if (is_in_this_file(type.decl)) return;
        for (const auto &field : type.fields) {
            if (field.is_pub) continue;
            diags_.report(Diagnostic::error("private-field", std::format("'{}' can't be built here", type.decl.name))
                              .primary(at)
                              .because(std::format("its field '{}' isn't pub, so only {} can build one directly", field.name,
                                                   type.decl.name_location.file))
                              .suggest("make one with a function its module provides"));
            return;
        }
    }

    void Checker::check_method_is_visible(const ast::FunctionDecl &method, SourceLocation at) {
        if (method.is_pub || is_in_this_file(method)) return;
        diags_.report(Diagnostic::error("private-name", std::format("'{}' isn't pub, so only its own file can use it", method.name))
                          .primary(at)
                          .because(std::format("it's declared without pub at {}", where_declared(method))));
    }

    const Type *Checker::check_index(const ast::IndexExpr &index) {
        const Type *object = check_child(index.object);
        const Type *position = check_child(index.index);

        if (!is_error(position) && !is_integer(position))
            diags_.report(Diagnostic::error("bad-index", std::format("an index must be an integer, but this is '{}'",
                                                                     to_string(*position)))
                              .primary(index.index->span));

        switch (object->kind) {
            case Type::Kind::Error: return object;
            case Type::Kind::Array: return static_cast<const ArrayType *>(object)->element;
            case Type::Kind::Slice: return static_cast<const SliceType *>(object)->element;
            case Type::Kind::Pointer: return static_cast<const PointerType *>(object)->pointee;
            case Type::Kind::Str: return types_.builtin("u8"); // a str is bytes
            case Type::Kind::Struct:
                // names[2] is names.all()[2], for a List or anything else with funct all(self) @[]T
                if (const auto source = items_of(*index.object, object)) {
                    facts_->index_sources[&index] = source->first;
                    return source->second;
                }
                [[fallthrough]];
            default:
                diags_.report(Diagnostic::error("not-indexable", std::format("'{}' can't be indexed with [...]", to_string(*object)))
                                  .primary(index.object->span)
                                  .because("only arrays, slices, pointers, strings and Lists can"));
                return types_.error();
        }
    }

    // a[1..3] is a view of part of a: a slice, or for a str a str, pointing into the same memory
    const Type *Checker::check_slice(const ast::SliceExpr &slice) {
        const Type *object = check_child(slice.object);
        for (const auto *bound : {&slice.from, &slice.to}) {
            const Type *position = check_child(*bound);
            if (*bound && !is_error(position) && !is_integer(position))
                diags_.report(Diagnostic::error("bad-index", std::format("a range's ends must be integers, but this is '{}'", to_string(*position)))
                                  .primary((*bound)->span));
        }
        if (is_error(object)) return object;

        // a view of something gone after this line would point at freed memory
        if (needs_drop(object) && is_new_value(*slice.object)) {
            diags_.report(Diagnostic::error("slice-of-new", std::format("a part of a new '{}' can't be taken", to_string(*object)))
                              .primary(slice.object->span.length ? slice.object->span : slice.object->location)
                              .because("the part only points into it, and it's gone after this line")
                              .suggest("put it in a variable first"));
            return types_.error();
        }
        switch (object->kind) {
            case Type::Kind::Array: return types_.slice_of(static_cast<const ArrayType *>(object)->element);
            case Type::Kind::Slice:
            case Type::Kind::Str: return object;
            case Type::Kind::Struct:
                if (const auto source = items_of(*slice.object, object)) {
                    facts_->slice_sources[&slice] = source->first;
                    return types_.slice_of(source->second);
                }
                [[fallthrough]];
            default: {
                auto error = Diagnostic::error("not-sliceable", std::format("a part of a '{}' can't be taken with [..]", to_string(*object)))
                                 .primary(slice.object->span);
                if (object->kind == Type::Kind::Pointer)
                    error.because("a pointer doesn't know where its memory ends")
                        .suggest(std::format("make a slice with its length first, as in @[]{}(p, count)",
                                             to_string(*static_cast<const PointerType *>(object)->pointee)));
                else
                    error.because("only arrays, slices, strings and Lists have parts");
                diags_.report(std::move(error));
                return types_.error();
            }
        }
    }

    std::optional<LoopSource> Checker::slice_source(const ast::SliceExpr &slice, const Instance *in) const {
        const auto &sources = facts_for(in).slice_sources;
        const auto found = sources.find(&slice);
        if (found == sources.end()) return std::nullopt;
        return found->second;
    }

    const Type *Checker::check_if_expression(const ast::IfExpr &if_expr, const Type *expected) {
        check_condition(if_expr.condition);
        const Narrowing narrowing = if_expr.condition ? narrowing_of(*if_expr.condition) : Narrowing{};
        const auto saved = narrowed_;
        narrow(narrowing.when_true);
        const Type *then_type = check_child(if_expr.then_value, expected);
        narrowed_ = saved;

        narrow(narrowing.when_false);
        const Type *else_expected = expected ? expected : then_type;
        const Type *else_type = check_child(if_expr.else_value, is_error(else_expected) ? nullptr : else_expected);
        narrowed_ = saved;

        // into a union, each side only has to fit: if c { 1 } else { "one" } for an i32 | str
        if (expected && expected->kind == Type::Kind::Union) {
            if (if_expr.then_value) require(*if_expr.then_value, then_type, expected);
            if (if_expr.else_value) require(*if_expr.else_value, else_type, expected);
            if (needs_drop(expected)) {
                if (if_expr.then_value) note_stored(*if_expr.then_value);
                if (if_expr.else_value) note_stored(*if_expr.else_value);
            }
            return expected;
        }

        if (is_error(then_type)) return else_type;
        if (if_expr.else_value) require(*if_expr.else_value, else_type, then_type, if_expr.then_value->span);
        // the if gives a new value, so each side's is kept in it
        if (needs_drop(then_type)) {
            if (if_expr.then_value) note_stored(*if_expr.then_value);
            if (if_expr.else_value) note_stored(*if_expr.else_value);
        }
        return then_type;
    }

    const Type *Checker::check_tuple(const ast::TupleExpr &tuple, const Type *expected) {
        const TupleType *expected_tuple = nullptr;
        if (expected && expected->kind == Type::Kind::Tuple) expected_tuple = static_cast<const TupleType *>(expected);

        // with the same number of parts, each part is checked on its own: in (s, s.len) for an
        // @(str, i32), only the u64 needs converting
        const bool fits = expected_tuple && expected_tuple->elements.size() == tuple.elements.size();

        std::vector<const Type *> elements;
        for (std::size_t i = 0; i < tuple.elements.size(); ++i) {
            const Type *wanted = nullptr;
            if (expected_tuple && i < expected_tuple->elements.size()) wanted = expected_tuple->elements[i];
            const Type *found = check_child(tuple.elements[i], wanted);
            if (fits && tuple.elements[i]) require(*tuple.elements[i], found, wanted, std::nullopt);
            elements.push_back(fits ? wanted : found);
            if (tuple.elements[i]) note_stored(*tuple.elements[i]);
        }
        return types_.tuple_of(std::move(elements));
    }

    // @i64(x) converts, @Point(5, 6) builds a struct from its fields in order. Also catches
    // @Point::origin(), where the @ turns a call into a "type".
    const Type *Checker::check_construct(const ast::ConstructExpr &construct) {
        const auto *named = ast::as<ast::NamedType>(construct.type.get());
        const bool looks_like_a_call = named && named->path.size() > 1 && scope_->find(named->path[0]);

        if (looks_like_a_call) {
            const std::string callee = std::format("{}::{}", named->path[0], named->path[1]);
            const SourceLocation at_sign{.file = construct.location.file,
                                         .line = construct.location.line,
                                         .column = construct.location.column,
                                         .length = 1};
            diags_.report(Diagnostic::error("not-a-type", std::format("'{}' isn't a type", callee))
                              .primary(named->location)
                              .related(at_sign, "'@' means a type follows")
                              .fix(std::format("leave out the '@' to call '{}'", callee), {{at_sign, ""}}));
            for (const auto &arg : construct.args) check_child(arg);
            return types_.error();
        }

        const Type *type = construct.type ? resolve_type_once(*construct.type) : types_.error();
        const auto check_args_quietly = [&] {
            for (const auto &arg : construct.args) check_child(arg);
        };
        const auto wrong_count = [&](std::size_t wanted) {
            const std::string_view plural = wanted == 1 ? "" : "s";
            diags_.report(Diagnostic::error("argument-count", std::format("'@{}(...)' takes {} value{}, but got {}",
                                                                          to_string(*type), wanted, plural, construct.args.size()))
                              .primary(construct.span));
        };

        if (is_error(type)) {
            check_args_quietly();
            return type;
        }

        // @str(p) reads a C string, on purpose, so no warning. @str(bytes, count) is made from
        // the bytes as they are, with no \0 needed.
        if (type == types_.str() && construct.args.size() == 2) {
            const Type *bytes_type = types_.pointer_to(types_.builtin("u8"));
            const Type *count_type = types_.builtin("u64");
            const Type *bytes = check_child(construct.args[0], bytes_type);
            const Type *count = check_child(construct.args[1], count_type);
            if (construct.args[0]) require(*construct.args[0], bytes, bytes_type);
            if (construct.args[1]) require(*construct.args[1], count, count_type);
            return type;
        }
        if (type == types_.str()) {
            if (construct.args.size() != 1) {
                diags_.report(Diagnostic::error("argument-count", "@str(...) takes a C string, or bytes and a count")
                                  .primary(construct.span)
                                  .suggest("@str(c_string), or @str(bytes, count)"));
                check_args_quietly();
                return type;
            }
            const Type *value = check_child(construct.args[0], type);
            const bool convertible = is_error(value) || value == type || value == types_.pointer_to(types_.builtin("u8"));
            if (!convertible)
                diags_.report(Diagnostic::error("bad-conversion", std::format("can't convert '{}' to 'str'", to_string(*value)))
                                  .primary(construct.args[0]->span)
                                  .because("only C strings ('*u8') convert to 'str'"));
            return type;
        }

        // a conversion: one value of a number type, any number type, explicitly so no warning
        if (is_number(type) || type == types_.bool_type()) {
            if (construct.args.size() != 1) {
                wrong_count(1);
                check_args_quietly();
                return type;
            }
            const Type *value = check_child(construct.args[0], type);
            // an enum member to its number: @i32(Direction::South)
            const bool from_enum = is_integer(type) && value->kind == Type::Kind::Enum;
            const bool convertible = is_error(value) || from_enum || (is_number(type) ? is_number(value) : value == type);
            if (!convertible)
                diags_.report(Diagnostic::error("bad-conversion", std::format("can't convert '{}' to '{}'", to_string(*value),
                                                                              to_string(*type)))
                                  .primary(construct.args[0]->span));
            return type;
        }

        if (type->kind == Type::Kind::Struct) {
            check_can_build(static_cast<const StructType &>(*type), construct.span);
            const auto &fields = static_cast<const StructType *>(type)->fields;
            if (construct.args.size() != fields.size()) {
                wrong_count(fields.size());
                check_args_quietly();
                return type;
            }
            for (std::size_t i = 0; i < fields.size(); ++i) {
                const Type *value = check_child(construct.args[i], fields[i].type);
                if (construct.args[i]) require(*construct.args[i], value, fields[i].type, fields[i].location);
                if (construct.args[i]) note_stored(*construct.args[i]);
            }
            return type;
        }

        // @[]i32(items, count): a slice of count values, starting where items points
        if (type->kind == Type::Kind::Slice) {
            if (construct.args.size() != 2) {
                wrong_count(2);
                check_args_quietly();
                return type;
            }
            const Type *items_type = types_.pointer_to(static_cast<const SliceType *>(type)->element);
            const Type *count_type = types_.builtin("u64");
            const Type *items = check_child(construct.args[0], items_type);
            const Type *count = check_child(construct.args[1], count_type);
            if (construct.args[0]) require(*construct.args[0], items, items_type);
            if (construct.args[1]) require(*construct.args[1], count, count_type);
            return type;
        }

        if (type->kind == Type::Kind::Pointer) { // @*u8(p): from one pointer type to another
            if (construct.args.size() != 1) {
                wrong_count(1);
                check_args_quietly();
                return type;
            }
            const Type *value = check_child(construct.args[0], type);
            if (!is_error(value) && value->kind != Type::Kind::Pointer)
                diags_.report(Diagnostic::error("bad-conversion", std::format("can't convert '{}' to '{}'", to_string(*value),
                                                                              to_string(*type)))
                                  .primary(construct.args[0]->span));
            return type;
        }

        diags_.report(Diagnostic::error("bad-conversion", std::format("a '{}' can't be made with @{}(...)", to_string(*type),
                                                                      to_string(*type)))
                          .primary(construct.span));
        check_args_quietly();
        return type;
    }

    const Type *Checker::check_init_list(const ast::InitListExpr &list, const Type *expected) {
        const Type *type = list.type ? resolve_type_once(*list.type) : expected;
        const auto check_elements_quietly = [&] {
            for (const auto &element : list.elements) check_child(element.value);
        };

        if (type && is_error(type) && !list.type) {
            check_elements_quietly(); // what it's for already has an error
            return type;
        }
        if (!type) {
            diags_.report(Diagnostic::error("untyped-list", "can't tell what this { ... } makes")
                              .primary(list.span)
                              .suggest("write the type before it, as in @Point { x: 1, y: 2 } or @[]str {\"a\", \"b\"}"));
            check_elements_quietly();
            return types_.error();
        }
        if (is_error(type)) {
            check_elements_quietly();
            return type;
        }

        if (type->kind == Type::Kind::Struct) {
            check_can_build(static_cast<const StructType &>(*type), list.span);
            const auto &structure = static_cast<const StructType &>(*type);
            const auto &fields = structure.fields;
            const bool by_name = !list.elements.empty() && !element_field(list, 0, structure).empty();
            std::unordered_set<std::string_view> given;

            for (std::size_t i = 0; i < list.elements.size(); ++i) {
                const auto &element = list.elements[i];
                const std::string_view field_name = element_field(list, i, structure);
                const StructType::Field *field = nullptr;
                if (const auto *name = ast::as<ast::NameExpr>(element.value.get()); name && name->path.size() == 1 && field_name == name->path[0])
                    shorthand_values_.insert(element.value.get());

                if (by_name) {
                    for (const auto &candidate : fields)
                        if (candidate.name == field_name) field = &candidate;
                    if (!field) {
                        auto unknown = Diagnostic::error("unknown-field", std::format("'{}' has no field '{}'",
                                                                                      to_string(*type), field_name))
                                           .primary(element.value ? element.value->span : list.span);
                        std::size_t best = max_typo_distance(field_name) + 1;
                        const StructType::Field *close = nullptr;
                        for (const auto &candidate : fields) {
                            const std::size_t distance = edit_distance(field_name, candidate.name);
                            if (distance < best) {
                                best = distance;
                                close = &candidate;
                            }
                        }
                        if (close)
                            unknown.related(close->location, std::format("did you mean '{}'?", close->name));
                        diags_.report(std::move(unknown));
                    } else {
                        given.insert(field->name);
                    }
                } else if (i < fields.size()) {
                    field = &fields[i];
                    given.insert(field->name);
                }

                const Type *wanted = field ? field->type : nullptr;
                const Type *value = check_child(element.value, wanted);
                if (wanted && element.value) require(*element.value, value, wanted, field->location);
                if (element.value) note_stored(*element.value);
            }

            if (!by_name && list.elements.size() > fields.size()) {
                diags_.report(Diagnostic::error("too-many-values", std::format("'{}' has {} fields, but got {} values",
                                                                               to_string(*type), fields.size(),
                                                                               list.elements.size()))
                                  .primary(list.span));
            }
            for (std::size_t i = 0; i < fields.size(); ++i) {
                const auto &field = fields[i];
                if (given.contains(field.name) || structure.decl.fields[i].default_value) continue;
                diags_.report(Diagnostic::error("missing-field", std::format("'{}' needs a value for '{}'", to_string(*type),
                                                                             field.name))
                                  .primary(list.span)
                                  .related(field.location, "this field"));
                break; // one is enough to show what's wrong
            }
            return type;
        }

        if (type->kind == Type::Kind::Array || type->kind == Type::Kind::Slice) {
            const bool is_array = type->kind == Type::Kind::Array;
            const Type *element_type = is_array ? static_cast<const ArrayType *>(type)->element
                                                : static_cast<const SliceType *>(type)->element;
            for (const auto &element : list.elements) {
                const Type *value = check_child(element.value, element_type);
                if (!element.value) continue;
                require(*element.value, value, element_type);
                if (is_array) {
                    note_stored(*element.value);
                } else if (needs_drop(element_type) && is_new_value(*element.value)) {
                    diags_.report(Diagnostic::error("slice-of-new", std::format("a new '{}' can't be kept in a slice", to_string(*element_type)))
                                      .primary(element.value->span.length ? element.value->span : element.value->location)
                                      .because("a slice only points at values kept somewhere else, so this one would be gone after this line")
                                      .suggest(std::format("make it an array, as in @[{}]{}, or put it in a variable first", list.elements.size(),
                                                           to_string(*element_type))));
                }
            }
            if (is_array && list.elements.size() != static_cast<const ArrayType *>(type)->length) {
                diags_.report(Diagnostic::error("array-length", std::format("'{}' holds {} values, but got {}", to_string(*type),
                                                                            static_cast<const ArrayType *>(type)->length,
                                                                            list.elements.size()))
                                  .primary(list.span));
            }
            return type;
        }

        diags_.report(Diagnostic::error("bad-list", std::format("a '{}' can't be made from {{ ... }}", to_string(*type)))
                          .primary(list.span)
                          .because("{ ... } makes structs and arrays"));
        check_elements_quietly();
        return type;
    }

    namespace {
        bool contains_type_parameter(const Type *type);
    }

    const Type *Checker::check_lambda(const ast::LambdaExpr &lambda, const Type *expected) {
        const FunctionType *wanted = nullptr;
        if (expected && expected->kind == Type::Kind::Function) wanted = static_cast<const FunctionType *>(expected);

        // A lambda's own scope marks the edge: names found beyond it belong to the code around it,
        // and its locals can't be used from inside (see check_name).
        Scope parameters(scope_, true);
        Scope *outer = scope_;
        scope_ = &parameters;

        std::vector<const Type *> params;
        for (std::size_t i = 0; i < lambda.params.size(); ++i) {
            const auto &param = lambda.params[i];
            const Type *type = nullptr;
            if (param.type) {
                type = resolve_type(*param.type);
                if (param.is_variadic) type = types_.slice_of(type);
            } else if (wanted && i < wanted->params.size() && !contains_type_parameter(wanted->params[i])) {
                type = wanted->params[i];
            } else {
                diags_.report(Diagnostic::error("untyped-param", std::format("can't tell what type '{}' is", param.name))
                                  .primary(param.name_location)
                                  .because("nothing around this lambda says what it takes")
                                  .suggest("write its type", {{SourceLocation{.file = param.name_location.file,
                                                                              .line = param.name_location.line,
                                                                              .column = param.name_location.column +
                                                                                        param.name_location.length},
                                                                " @i32"}}));
                type = types_.error();
            }
            params.push_back(type);
            declare(parameters, Symbol{.kind = Symbol::Kind::Parameter, .name = param.name, .location = param.name_location, .type = type});
        }

        // its result: as written, or as the context wants, or from what `= expr` gives, or nothing
        const Type *result = nullptr;
        if (lambda.return_type) result = resolve_type(*lambda.return_type);
        else if (wanted && !contains_type_parameter(wanted->result)) result = wanted->result;
        else if (!lambda.has_expression_body && !wanted) result = types_.void_type();

        // with &total: each must be a variable around the lambda that can change
        for (const auto &shared : lambda.shared) {
            const Symbol *symbol = outer->find(shared.name);
            const bool is_variable = symbol && (symbol->kind == Symbol::Kind::Variable || symbol->kind == Symbol::Kind::Parameter);
            if (!is_variable) {
                diags_.report(Diagnostic::error("bad-share", std::format("there's no variable '{}' around this lambda to share", shared.name))
                                  .primary(shared.location));
            } else if (symbol->is_const) {
                diags_.report(Diagnostic::error("bad-share", std::format("'{}' is a const, so sharing it to change it doesn't work", shared.name))
                                  .primary(shared.location)
                                  .related(symbol->location, "declared here")
                                  .fix("leave it out: the lambda gets a copy", {Edit{shared.location, ""}}));
            }
        }

        const Body outer_body = body_;
        const auto outer_narrowed = std::exchange(narrowed_, {}); // it runs later, when that may have changed
        lambdas_.push_back(LambdaContext{.lambda = &lambda, .edge = &parameters, .captures = {}, .shared_variables = {}});
        body_ = Body{.result = result, .written_result = lambda.return_type.get(), .loop_depth = 0};
        const std::size_t errors_before = diags_.error_count();
        if (lambda.body) check_statement(*lambda.body);
        decide_moves();
        if (diags_.error_count() == errors_before) warn_unchanged_vars();
        if (!body_.result) body_.result = types_.void_type();
        result = body_.result;
        body_ = outer_body;
        narrowed_ = outer_narrowed;
        LambdaContext context = std::move(lambdas_.back());
        lambdas_.pop_back();
        facts_->captures[&lambda] = std::move(context.captures);
        for (const ast::Variable *variable : context.shared_variables) body_.changed.insert(variable);

        if (lambda.body && !gives_nothing(result) && !is_error(result) && !always_returns(*lambda.body)) {
            diags_.report(Diagnostic::error("missing-return", "this lambda can reach its end without returning a value")
                              .primary(lambda.location));
        }

        scope_ = outer;
        const bool is_variadic = !lambda.params.empty() && lambda.params.back().is_variadic;
        return types_.function(std::move(params), result, is_variadic);
    }

    // ---- comparing types ------------------------------------------------------------------------

    void Checker::require(const ast::Expr &expr, const Type *found, const Type *wanted,
                          std::optional<SourceLocation> wanted_from) {
        if (found == wanted || is_error(found) || is_error(wanted)) return;
        if (fits_in_union(found, wanted)) return; // a Circle, or a Circle | Rect, where Circle | Rect | Triangle goes
        if (const InterfaceType *interface = interface_it_fits(found, wanted)) {
            keep_as_interface(expr, found, *interface);
            return;
        }
        if (found->kind == Type::Kind::Union && static_cast<const UnionType *>(found)->index_of(wanted)) {
            report_not_narrowed(expr, found, wanted);
            return;
        }

        if (is_number(found) && is_number(wanted)) {
            warn_implicit_conversion(expr, found, wanted);
            return;
        }

        const Type *c_string = types_.pointer_to(types_.builtin("u8"));
        if (found == c_string && wanted == types_.str()) {
            warn_c_string_conversion(expr);
            return;
        }
        if (found == types_.str() && wanted == c_string) {
            report_str_to_c_string(expr, wanted_from);
            return;
        }

        auto mismatch = Diagnostic::error("type-mismatch", std::format("expected '{}' but found '{}'", to_string(*wanted),
                                                                       to_string(*found)))
                            .primary(expr.span, std::format("this is '{}'", to_string(*found)));
        if (wanted_from) mismatch.related(*wanted_from, std::format("'{}' because of this", to_string(*wanted)));
        if (wanted->kind == Type::Kind::Interface && found->kind == Type::Kind::Struct) {
            const auto &interface = static_cast<const InterfaceType &>(*wanted).decl;
            mismatch.because(std::format("'{}' isn't a '{}'", to_string(*found), interface.name))
                .suggest(std::format("implement it: extend {}: {} {{ ... }}", to_string(*found), interface.name));
        }
        diags_.report(std::move(mismatch));
    }

    // The interface a Square goes into, where a Shape, or a union with a Shape in it, is wanted
    const InterfaceType *Checker::interface_it_fits(const Type *found, const Type *wanted) const {
        const auto fits = [&](const Type *place) -> const InterfaceType * {
            if (place->kind != Type::Kind::Interface) return nullptr;
            const auto *interface = static_cast<const InterfaceType *>(place);
            return implementations_.contains({found, &interface->decl}) ? interface : nullptr;
        };
        if (const InterfaceType *interface = fits(wanted)) return interface;
        if (wanted->kind != Type::Kind::Union) return nullptr;
        for (const Type *part : static_cast<const UnionType *>(wanted)->parts)
            if (const InterfaceType *interface = fits(part)) return interface;
        return nullptr;
    }

    // A Square going into a Shape takes its functions along, found here once for each type: the
    // instances of a generic struct's, and its copy, as a Shape can be copied
    void Checker::keep_as_interface(const ast::Expr &expr, const Type *found, const InterfaceType &interface) {
        const SourceLocation at = expr.span.length ? expr.span : expr.location;
        if (const Type *part = uncopyable_part(found, at)) {
            diags_.report(Diagnostic::error("cant-copy", std::format("a '{}' can't be kept as a '{}'", to_string(*found), interface.decl.name))
                              .primary(at)
                              .because(std::format("a '{}' can be copied, and '{}' has its own drop, with no funct copy(self)", interface.decl.name,
                                                   to_string(*part))));
            return;
        }
        const auto key = std::pair{found, &interface.decl};
        if (interface_tables_.contains(key)) return;
        std::vector<StructMethod> table;
        for (const ast::FunctionDecl *required : interface_methods(interface.decl)) {
            const ast::FunctionDecl *method = find_method(found, required->name);
            const Instance *instance = method && generic_extends_.contains(method) ? instantiate_method(*method, found, at) : nullptr;
            table.push_back(StructMethod{.method = method, .instance = instance});
        }
        interface_tables_[key] = std::move(table);
    }

    // The ones a value of the interface can be asked for: those that take self
    std::vector<const ast::FunctionDecl *> Checker::interface_methods(const ast::InterfaceDecl &interface) {
        std::vector<const ast::FunctionDecl *> methods;
        for (const auto &function : interface.functions)
            if (function && !function->params.empty() && function->params.front().is_self) methods.push_back(function.get());
        return methods;
    }

    const std::vector<StructMethod> &Checker::interface_table(const Type *type, const InterfaceType &interface) const {
        return interface_tables_.at({type, &interface.decl});
    }

    std::optional<std::size_t> Checker::interface_call(const ast::CallExpr &call, const Instance *in) const {
        const auto &calls = facts_for(in).interface_calls;
        const auto found = calls.find(&call);
        if (found == calls.end()) return std::nullopt;
        return found->second;
    }

    // s.area() on a Shape: whatever s holds has its own area, found when it runs
    const Type *Checker::check_interface_call(const ast::CallExpr &call, const ast::MemberExpr &member, const InterfaceType &owner) {
        const std::vector<const ast::FunctionDecl *> methods = interface_methods(owner.decl);
        for (std::size_t i = 0; i < methods.size(); ++i) {
            if (methods[i]->name != member.member) continue;
            const auto &type = function_type(*methods[i]);
            if (methods[i]->params.front().by_reference) check_self_can_change(member, *methods[i]);
            facts_->interface_calls[&call] = i;
            facts_->expression_types[&member] = &type;
            check_arguments(call, type, 1, methods[i]->name_location);
            return type.result;
        }
        auto error = Diagnostic::error("unknown-member", std::format("'{}' has no function '{}'", owner.decl.name, member.member))
                         .primary(member.member_location);
        if (std::ranges::any_of(owner.decl.functions, [&](const auto &f) { return f && f->name == member.member; }))
            error.because("it doesn't take self, so it belongs to each type, not to a value");
        diags_.report(std::move(error));
        for (const auto &arg : call.args) check_child(arg);
        return types_.error();
    }

    bool Checker::fits_in_union(const Type *found, const Type *wanted) const {
        if (wanted->kind != Type::Kind::Union) return false;
        const auto &union_type = static_cast<const UnionType &>(*wanted);
        return std::ranges::all_of(parts_of(found), [&](const Type *part) { return union_type.index_of(part).has_value(); });
    }

    // a ?i32 where an i32 is wanted: it has to be checked first
    void Checker::report_not_narrowed(const ast::Expr &expr, const Type *found, const Type *wanted) {
        const auto &whole = static_cast<const UnionType &>(*found);
        const bool optional = whole.index_of(types_.null_type()).has_value();
        const bool fails = !whole.errors.empty() && !whole.is_error_part(wanted);
        const auto *name = ast::as<ast::NameExpr>(&expr);
        const std::string what = name ? std::string(name->path.back()) : "it";

        std::string message = std::format("this might not be '{}'", to_string(*wanted));
        if (fails) message = std::format("this might be an error, but it needs to be '{}'", to_string(*wanted));
        else if (optional) message = std::format("this might be null, but it needs to be '{}'", to_string(*wanted));
        auto error = Diagnostic::error("not-narrowed", message).primary(expr.span, std::format("this is '{}'", to_string(*found)));
        if (fails) {
            error.suggest("pass the error on with try, or catch it with else");
        } else if (optional) {
            error.suggest(name ? std::format("check it first with if {} != null, or give a fallback with {} else ...", what, what)
                               : "give a fallback with else ...");
        } else {
            error.suggest(name ? std::format("check it first with if {} is {}, or switch on it", what, to_string(*wanted)) : "switch on it");
        }
        diags_.report(std::move(error));
    }

    // A C string becomes a str by counting its bytes up to the \0, so it's allowed, with a warning.
    void Checker::warn_c_string_conversion(const ast::Expr &expr) {
        auto warning = Diagnostic::warning("implicit-conversion", "a C string is converted to 'str' here")
                           .primary(expr.span, "this is '*u8'")
                           .because("this counts the bytes up to the \\0, which takes longer the longer the string is, "
                                    "and expects a \\0 to be there");
        const auto &span = expr.span;
        if (span.length > 0) {
            const SourceLocation start{.file = span.file, .line = span.line, .column = span.column};
            const SourceLocation end{.file = span.file, .line = span.line, .column = span.column + span.length};
            warning.fix("convert it explicitly", {{start, "@str("}, {end, ")"}});
        }
        diags_.report(std::move(warning));
    }

    // The other way isn't allowed: a str needn't end in \0, and C would read past its end.
    // Literals do end in one, so those are fine, and never get here.
    void Checker::report_str_to_c_string(const ast::Expr &expr, std::optional<SourceLocation> wanted_from) {
        auto error = Diagnostic::error("type-mismatch", "a 'str' can't be used as a C string")
                         .primary(expr.span, "this is 'str'")
                         .because("a str has a length instead of a \\0 at its end, so C would read past it");
        if (wanted_from) error.related(*wanted_from, "'*u8' because of this");
        const auto &span = expr.span;
        if (span.length > 0) {
            const SourceLocation end{.file = span.file, .line = span.line, .column = span.column + span.length};
            error.suggest("if you know it ends in \\0, pass its bytes with .ptr", {{end, ".ptr"}});
        }
        diags_.report(std::move(error));
    }

    namespace {
        // Whether converting can change the value: a u8 can't hold 300, an i32 can't hold 2.5.
        bool may_lose_data(const Type *from, const Type *to) {
            const auto integer_bits = [](const Type *type) -> unsigned {
                if (type->kind == Type::Kind::Rune) return 32;
                return static_cast<const IntegerType *>(type)->bits;
            };
            const auto is_signed = [](const Type *type) {
                return type->kind == Type::Kind::Rune || static_cast<const IntegerType *>(type)->is_signed;
            };

            const bool from_float = from->kind == Type::Kind::Float;
            const bool to_float = to->kind == Type::Kind::Float;
            if (from_float && !to_float) return true;
            if (from_float && to_float)
                return static_cast<const FloatType *>(to)->bits < static_cast<const FloatType *>(from)->bits;
            if (to_float) { // a float holds integers exactly only up to its mantissa: 24 bits for f32, 53 for f64
                const unsigned mantissa = static_cast<const FloatType *>(to)->bits == 32 ? 24 : 53;
                return integer_bits(from) > mantissa;
            }
            if (is_signed(from) && !is_signed(to)) return true; // negative numbers
            if (!is_signed(from) && is_signed(to)) return integer_bits(to) <= integer_bits(from);
            return integer_bits(to) < integer_bits(from);
        }
    } // namespace

    // Only when the value may change: an i32 into an i64, or an f32 into an f64, is silent
    void Checker::warn_implicit_conversion(const ast::Expr &expr, const Type *from, const Type *to) {
        if (!may_lose_data(from, to)) return;
        auto warning = Diagnostic::warning("implicit-conversion", std::format("'{}' is converted to '{}' here",
                                                                              to_string(*from), to_string(*to)))
                           .primary(expr.span, std::format("this is '{}'", to_string(*from)))
                           .because(std::format("a '{}' can't hold every '{}', so the value may change", to_string(*to),
                                                to_string(*from)));

        // wrap it: x becomes @i64(x), which says the same thing on purpose
        const auto &span = expr.span;
        if (span.length > 0) {
            const SourceLocation start{.file = span.file, .line = span.line, .column = span.column};
            const SourceLocation end{.file = span.file, .line = span.line, .column = span.column + span.length};
            warning.fix("convert it explicitly", {{start, std::format("@{}(", to_string(*to))}, {end, ")"}});
        }
        diags_.report(std::move(warning));
    }

    bool Checker::is_assignable(const ast::Expr &target, const Symbol **constant) const {
        switch (target.kind) {
            case ast::Expr::Kind::Name: {
                const auto *name = ast::as<ast::NameExpr>(&target);
                if (name->path.size() != 1) return false;
                const Symbol *symbol = scope_->find(name->path[0]);
                if (!symbol) return true; // already an unknown name; don't add a second error
                const bool is_variable = symbol->kind == Symbol::Kind::Variable ||
                                         symbol->kind == Symbol::Kind::Parameter || symbol->kind == Symbol::Kind::Global;
                if (is_variable && symbol->is_const) {
                    if (constant) *constant = symbol;
                    return false;
                }
                return is_variable && !is_copied_capture(target);
            }
            case ast::Expr::Kind::Member: {
                // p.x = 1 changes p, unless p points to the struct: then it changes what p points to
                const auto &object = *ast::as<ast::MemberExpr>(&target)->object;
                if (checked_type(object)->kind == Type::Kind::Pointer) return true;
                return is_assignable(object, constant);
            }
            case ast::Expr::Kind::Index: {
                // the same for a[0] = 1: slices and pointers point to their elements
                const auto &object = *ast::as<ast::IndexExpr>(&target)->object;
                const Type *type = checked_type(object);
                if (type->kind == Type::Kind::Pointer || type->kind == Type::Kind::Slice) return true;
                return is_assignable(object, constant);
            }
            case ast::Expr::Kind::Unary:
                return ast::as<ast::UnaryExpr>(&target)->op == TokenKind::Star; // *p = 1
            default:
                return false;
        }
    }

    void Checker::mark_changed(const ast::Expr &target) {
        switch (target.kind) {
            case ast::Expr::Kind::Name: {
                const auto *name = ast::as<ast::NameExpr>(&target);
                if (name->path.size() != 1) return;
                const Symbol *symbol = scope_->find(name->path[0]);
                if (symbol && symbol->variable) body_.changed.insert(symbol->variable);
                return;
            }
            case ast::Expr::Kind::Member: {
                const auto &object = *ast::as<ast::MemberExpr>(&target)->object;
                if (checked_type(object)->kind != Type::Kind::Pointer) mark_changed(object);
                return;
            }
            case ast::Expr::Kind::Index: {
                const auto &object = *ast::as<ast::IndexExpr>(&target)->object;
                const Type *type = checked_type(object);
                if (type->kind != Type::Kind::Pointer && type->kind != Type::Kind::Slice) mark_changed(object);
                return;
            }
            default:
                return;
        }
    }

    // var total = 0 that never changes: const says so, and keeps it from changing by mistake
    void Checker::warn_unchanged_vars() {
        // the order they're written in, so the warnings are too
        std::vector<const ast::Variable *> unused;
        for (const auto &[variable, local] : body_.locals)
            if (!used_.contains(variable) && !variable->name.starts_with('_')) unused.push_back(variable);
        std::ranges::sort(unused, [](const ast::Variable *a, const ast::Variable *b) {
            return std::pair(a->name_location.line, a->name_location.column) < std::pair(b->name_location.line, b->name_location.column);
        });
        for (const ast::Variable *variable : unused) {
            if (!warned_unchanged_.insert(variable).second) continue;
            // _name, not _: const _ = f() drops the value at once, and _name keeps it to the end
            SourceLocation start_of_name = variable->name_location;
            start_of_name.length = 0;
            diags_.report(Diagnostic::warning("never-used", std::format("'{}' is never used", variable->name))
                              .primary(variable->name_location)
                              .suggest(std::format("call it _{} if it's unused on purpose", variable->name),
                                       {Edit{start_of_name, "_"}})
                              .suggest("remove it if it isn't needed"));
        }

        for (const auto &[variable, keyword] : body_.vars) {
            if (!used_.contains(variable)) continue; // never used says enough
            // a generic body is checked once for each set of types, but warned about once
            if (body_.changed.contains(variable) || !warned_unchanged_.insert(variable).second) continue;
            SourceLocation var = keyword;
            var.length = 3;
            diags_.report(Diagnostic::warning("never-changed", std::format("'{}' never changes, so it can be a const", variable->name))
                              .primary(variable->name_location)
                              .fix("make it a const", {Edit{var, "const"}}));
        }
    }

    // ---- ownership --------------------------------------------------------------------------

    bool Checker::needs_drop(const Type *type) const {
        if (const auto known = needs_drop_.find(type); known != needs_drop_.end()) return known->second;
        needs_drop_[type] = false; // for now, in case it points back at itself

        bool result = false;
        switch (type->kind) {
            case Type::Kind::Str:
            case Type::Kind::Function:  // what a lambda took from around it goes with the last copy
            case Type::Kind::Interface: // the value it holds, wherever it is
                result = true;
                break;
            case Type::Kind::Array:
                result = needs_drop(static_cast<const ArrayType *>(type)->element);
                break;
            case Type::Kind::Tuple:
                result = std::ranges::any_of(static_cast<const TupleType *>(type)->elements, [&](const Type *e) { return needs_drop(e); });
                break;
            case Type::Kind::Union:
                result = std::ranges::any_of(static_cast<const UnionType *>(type)->parts, [&](const Type *p) { return needs_drop(p); });
                break;
            case Type::Kind::Struct: {
                const auto *structure = static_cast<const StructType *>(type);
                result = drop_method(type) ||
                         std::ranges::any_of(structure->fields, [&](const auto &field) { return needs_drop(field.type); });
                break;
            }
            default:
                break; // numbers, pointers and slices own nothing: a slice only points at its values
        }
        needs_drop_[type] = result;
        return result;
    }

    const ast::FunctionDecl *Checker::drop_method(const Type *type) const {
        return type->kind == Type::Kind::Struct ? find_method(type, "drop") : nullptr;
    }

    // The first part of type that .copy() can't copy: one with its own drop and no funct
    // copy(self) of its own. Null if there's none. The copy methods found are kept for codegen,
    // so copying a (str, List<str>) copies the List with List's copy.
    const Type *Checker::uncopyable_part(const Type *type, SourceLocation at) {
        const auto first_of = [&](const auto &types) -> const Type * {
            for (const Type *each : types)
                if (const Type *part = uncopyable_part(each, at)) return part;
            return nullptr;
        };
        switch (type->kind) {
            case Type::Kind::Array: return uncopyable_part(static_cast<const ArrayType *>(type)->element, at);
            case Type::Kind::Tuple: return first_of(static_cast<const TupleType *>(type)->elements);
            case Type::Kind::Union: return first_of(static_cast<const UnionType *>(type)->parts);
            case Type::Kind::Struct: {
                if (copy_methods_.contains(type)) return nullptr;
                if (const ast::FunctionDecl *copy = find_method(type, "copy");
                    copy && copy->params.size() == 1 && copy->params.front().is_self) {
                    const Instance *instance = generic_extends_.contains(copy) ? instantiate_method(*copy, type, at) : nullptr;
                    const Type *result = instance ? instance->type->result : function_type(*copy).result;
                    if (result == type) {
                        copy_methods_[type] = StructMethod{.method = copy, .instance = instance};
                        return nullptr;
                    }
                }
                if (drop_method(type)) return type;
                std::vector<const Type *> fields;
                for (const auto &field : static_cast<const StructType *>(type)->fields) fields.push_back(field.type);
                return first_of(fields);
            }
            default: return nullptr;
        }
    }

    std::optional<StructMethod> Checker::copy_method(const Type *type) const {
        const auto found = copy_methods_.find(type);
        if (found == copy_methods_.end()) return std::nullopt;
        return found->second;
    }

    bool Checker::has_own_drop(const Type *type) const {
        switch (type->kind) {
            case Type::Kind::Array: return has_own_drop(static_cast<const ArrayType *>(type)->element);
            case Type::Kind::Tuple:
                return std::ranges::any_of(static_cast<const TupleType *>(type)->elements, [&](const Type *e) { return has_own_drop(e); });
            case Type::Kind::Union:
                return std::ranges::any_of(static_cast<const UnionType *>(type)->parts, [&](const Type *p) { return has_own_drop(p); });
            case Type::Kind::Struct:
                return drop_method(type) || std::ranges::any_of(static_cast<const StructType *>(type)->fields,
                                                                [&](const auto &field) { return has_own_drop(field.type); });
            default: return false;
        }
    }

    void Checker::check_drop_method(const ast::FunctionDecl &method, const Type *owner) {
        const bool takes_self_only = method.params.size() == 1 && method.params[0].is_self && method.params[0].by_reference;
        const bool returns_nothing = !method.return_type;
        if (takes_self_only && returns_nothing && method.generic_params.empty()) return;
        diags_.report(Diagnostic::error("bad-drop", "drop has to be funct drop(&self)")
                          .primary(method.name_location)
                          .because(std::format("it runs by itself when a '{}' goes away, so nothing can be passed to it or "
                                               "come back from it",
                                               to_string(*owner))));
    }

    bool Checker::is_new_value(const ast::Expr &expr) const {
        switch (expr.kind) {
            case ast::Expr::Kind::Call:
            case ast::Expr::Kind::Format:
            case ast::Expr::Kind::Tuple:
            case ast::Expr::Kind::If:
            case ast::Expr::Kind::Switch:
            case ast::Expr::Kind::Else:
            case ast::Expr::Kind::Try:
            case ast::Expr::Kind::Lambda: // what it took is its own
                return true;
            case ast::Expr::Kind::InitList: {
                const auto found = facts_->expression_types.find(&expr);
                return found != facts_->expression_types.end() && found->second->kind != Type::Kind::Slice;
            }
            case ast::Expr::Kind::Construct: {
                // @str(p) only borrows C's text; @Point(...) is a new struct
                const auto found = facts_->expression_types.find(&expr);
                return found != facts_->expression_types.end() && found->second->kind != Type::Kind::Str;
            }
            case ast::Expr::Kind::Binary: { // "a" + b makes new text
                const auto found = facts_->expression_types.find(&expr);
                return found != facts_->expression_types.end() && found->second->kind == Type::Kind::Str;
            }
            default:
                return false;
        }
    }

    void Checker::note_stored(const ast::Expr &expr) {
        const auto found = facts_->expression_types.find(&expr);
        if (found == facts_->expression_types.end()) return;
        const Type *type = found->second;
        if (is_error(type) || !needs_drop(type)) return;

        if (is_new_value(expr)) {
            facts_->temporaries.erase(&expr); // kept, so it isn't dropped after the statement
            return;
        }

        const auto cant_copy = [&] {
            diags_.report(Diagnostic::error("cant-copy", std::format("a '{}' can't be copied", to_string(*type)))
                              .primary(expr.span.length ? expr.span : expr.location)
                              .because("it has its own drop, so a copy would close or free the same thing twice")
                              .suggest("use it here for the last time, so it's handed over, or pass a pointer to it"));
        };

        switch (expr.kind) {
            case ast::Expr::Kind::String:
            case ast::Expr::Kind::Construct:
                return; // a literal, or text borrowed from C: nothing to free, so nothing to copy

            case ast::Expr::Kind::Name: {
                const auto &name = *ast::as<ast::NameExpr>(&expr);
                // a function by name is a new value each time, with nothing shared
                if (const auto decl = facts_->declarations.find(&name);
                    decl != facts_->declarations.end() && decl->second->kind == ast::Decl::Kind::Function)
                    return;
                if (facts_->instances_called.contains(&name)) return;
                if (const auto read = body_.reads.find(&name); read != body_.reads.end()) {
                    // a local: handed over if this is its last use, which is only known at the end
                    body_.stored.push_back(Body::StoredRead{
                        .name = &name, .variable = read->second.first, .order = read->second.second, .leaves = body_.returning});
                    return;
                }
                facts_->stores[&expr] = Store::Copy;
                if (has_own_drop(type)) return cant_copy();
                const Symbol *symbol = name.path.size() == 1 ? scope_->find(name.path[0]) : nullptr;
                const std::string quoted = std::format("'{}'", name.path.back());
                if (symbol && symbol->kind == Symbol::Kind::Parameter) {
                    report_implicit_copy(expr, quoted, std::format("{} is lent by the caller, so it can't be handed on", quoted),
                                         std::nullopt);
                } else if (symbol && symbol->is_case_name) {
                    report_implicit_copy(expr, quoted, std::format("{} is still part of the switch's subject", quoted), std::nullopt);
                } else if (symbol && symbol->is_element) {
                    report_implicit_copy(expr, quoted, std::format("{} is still part of the list being looped over", quoted),
                                         std::nullopt);
                } else if (!symbol || symbol->kind == Symbol::Kind::Global) {
                    // const GREETING = "hi" owns no memory, so copying it costs nothing
                    const auto *global = ast::as<ast::VarDecl>(declaration_of(name));
                    const bool literal = global && global->variable.is_const && global->variable.value &&
                                         global->variable.value->kind == ast::Expr::Kind::String;
                    if (literal) return;
                    report_implicit_copy(expr, quoted, std::format("{} is a global, which keeps its own", quoted), std::nullopt);
                }
                return;
            }

            default: {
                // p.name, list[0], *p: part of something else, which keeps its own
                facts_->stores[&expr] = Store::Copy;
                if (has_own_drop(type)) return cant_copy();
                const ast::Expr *whole = nullptr;
                if (const auto *member = ast::as<ast::MemberExpr>(&expr)) whole = member->object.get();
                if (const auto *index = ast::as<ast::IndexExpr>(&expr)) whole = index->object.get();
                if (whole && is_new_value(*whole)) return; // part of a value that's gone after this line anyway

                const std::string path = place_text(expr);
                report_implicit_copy(expr, path.empty() ? "this" : std::format("'{}'", path),
                                     "it's part of something that keeps its own", std::nullopt);
                return;
            }
        }
    }

    // A variable stored somewhere is handed over when nothing reads it afterwards. Read again
    // later, or in a loop that comes back to it, it's copied instead.
    void Checker::decide_moves() {
        for (const auto &stored : body_.stored) {
            const Body::Local &local = body_.locals[stored.variable];
            const Body::Read *again = nullptr;
            bool in_loop = false;
            bool in_defer = false;
            for (const auto &read : local.reads) {
                if (read.order == stored.order) {
                    in_loop = read.loop_depth > local.loop_depth;
                    in_defer = read.in_defer;
                } else if (((read.order > stored.order && !stored.leaves) || read.in_defer) && !again) {
                    again = &read;
                }
            }

            const bool moves = !again && (!in_loop || stored.leaves) && !in_defer;
            facts_->stores[stored.name] = moves ? Store::Move : Store::Copy;
            if (moves) continue;

            const Type *type = facts_->expression_types.at(stored.name);
            const std::string quoted = std::format("'{}'", stored.name->path.back());
            if (has_own_drop(type)) {
                // a List knows how to copy itself, but that's never done without saying so
                const SourceLocation at = stored.name->span.length ? stored.name->span : stored.name->location;
                const bool has_copy = find_method(type, "copy") && at.length > 0;
                auto error = Diagnostic::error("cant-copy", has_copy ? std::format("{} has to be copied with .copy()", quoted)
                                                                     : std::format("{} can't be copied", quoted))
                                 .primary(stored.name->location)
                                 .related(again ? again->at : stored.name->location, again ? "used again here" : "");
                if (has_copy) {
                    error.because(std::format("it can't be handed over, and a '{}' is only copied when asked", to_string(*type)))
                        .fix("copy it", copy_edits(*stored.name, at));
                } else {
                    error.because("it has its own drop, so a copy would close or free the same thing twice")
                        .suggest("make this its last use, so it's handed over");
                }
                diags_.report(std::move(error));
                continue;
            }
            if (!local.may_own || in_defer) continue; // a literal costs nothing to copy
            const std::string why = again ? std::format("{} is used again after this, so it can't be handed over", quoted)
                                          : std::format("this runs again each time round the loop, so {} can't be handed over", quoted);
            report_implicit_copy(*stored.name, quoted, why, again ? std::optional(again->at) : std::nullopt);
        }
    }

    // Copying a function value only counts one more user of what it took, so it costs nothing
    bool Checker::copies_cheaply(const Type *type) const {
        if (!needs_drop(type)) return true;
        switch (type->kind) {
            case Type::Kind::Function: return true;
            case Type::Kind::Array: return copies_cheaply(static_cast<const ArrayType *>(type)->element);
            case Type::Kind::Tuple:
                return std::ranges::all_of(static_cast<const TupleType *>(type)->elements, [&](const Type *e) { return copies_cheaply(e); });
            case Type::Kind::Union:
                return std::ranges::all_of(static_cast<const UnionType *>(type)->parts, [&](const Type *p) { return copies_cheaply(p); });
            case Type::Kind::Struct:
                return !drop_method(type) && std::ranges::all_of(static_cast<const StructType *>(type)->fields,
                                                                 [&](const auto &field) { return copies_cheaply(field.type); });
            default: return false;
        }
    }

    void Checker::report_implicit_copy(const ast::Expr &expr, std::string what, std::string why,
                                       std::optional<SourceLocation> used_again) {
        if (const auto found = facts_->expression_types.find(&expr); found != facts_->expression_types.end() && copies_cheaply(found->second))
            return;
        const SourceLocation at = expr.span.length ? expr.span : expr.location;
        auto warning = Diagnostic::warning("implicit-copy", std::format("{} is copied here", what))
                           .primary(at, "a copy is made")
                           .because(std::move(why));
        if (used_again) warning.related(*used_again, "used again here");
        if (at.length > 0) warning.fix("make the copy on purpose", copy_edits(expr, at));
        diags_.report(std::move(warning));
    }

    // x becomes x.copy(); in @Count { word, times } the word becomes word: word.copy()
    std::vector<Edit> Checker::copy_edits(const ast::Expr &expr, SourceLocation at) const {
        SourceLocation end = at;
        end.column += at.length;
        end.length = 0;
        std::vector<Edit> edits;
        if (const auto *name = ast::as<ast::NameExpr>(&expr); name && shorthand_values_.contains(&expr)) {
            SourceLocation start = at;
            start.length = 0;
            edits.push_back(Edit{start, std::format("{}: ", name->path[0])});
        }
        edits.push_back(Edit{end, ".copy()"});
        return edits;
    }

    // The field an item of @Point { ... } goes to: the one it names, as in x: 1, or for {x, y}
    // where each lone name is a different field, the field of that name. Empty for one given by
    // where it is, as in {1, 2}.
    std::string_view Checker::element_field(const ast::InitListExpr &list, std::size_t i, const StructType &type) {
        if (!list.elements[i].field.empty()) return list.elements[i].field;
        std::unordered_set<std::string_view> names;
        for (const auto &element : list.elements) {
            const auto *name = ast::as<ast::NameExpr>(element.value.get());
            if (!name || name->path.size() != 1 || !name->generic_args.empty() || !has_field(&type, name->path[0])) return {};
            if (!names.insert(name->path[0]).second) return {};
        }
        return ast::as<ast::NameExpr>(list.elements[i].value.get())->path[0];
    }

    // ---- generics ---------------------------------------------------------------------------

    namespace {
        bool contains_type_parameter(const Type *type) {
            switch (type->kind) {
                case Type::Kind::TypeParameter: return true;
                case Type::Kind::Pointer: return contains_type_parameter(static_cast<const PointerType *>(type)->pointee);
                case Type::Kind::Array: return contains_type_parameter(static_cast<const ArrayType *>(type)->element);
                case Type::Kind::Slice: return contains_type_parameter(static_cast<const SliceType *>(type)->element);
                case Type::Kind::Tuple:
                    return std::ranges::any_of(static_cast<const TupleType *>(type)->elements, contains_type_parameter);
                case Type::Kind::Union:
                    return std::ranges::any_of(static_cast<const UnionType *>(type)->parts, contains_type_parameter);
                case Type::Kind::Struct:
                    return std::ranges::any_of(static_cast<const StructType *>(type)->type_args, contains_type_parameter);
                case Type::Kind::Function: {
                    const auto *function = static_cast<const FunctionType *>(type);
                    return contains_type_parameter(function->result) ||
                           std::ranges::any_of(function->params, contains_type_parameter);
                }
                default: return false;
            }
        }

        // Matches a parameter's type, such as *T or Pair<T, i32>, against an argument's, and
        // notes what each T must be. The first answer for a T stays; a later argument that
        // disagrees gets its error when the arguments are compared with what was worked out.
        void unify(const Type *pattern, const Type *actual, std::vector<const Type *> &found) {
            if (is_error(actual)) return;
            if (pattern->kind == Type::Kind::TypeParameter) {
                const std::size_t index = static_cast<const TypeParameterType *>(pattern)->index;
                if (index < found.size() && !found[index]) found[index] = actual;
                return;
            }
            if (pattern->kind != actual->kind) return;

            switch (pattern->kind) {
                case Type::Kind::Pointer:
                    unify(static_cast<const PointerType *>(pattern)->pointee, static_cast<const PointerType *>(actual)->pointee, found);
                    return;
                case Type::Kind::Array:
                    unify(static_cast<const ArrayType *>(pattern)->element, static_cast<const ArrayType *>(actual)->element, found);
                    return;
                case Type::Kind::Slice:
                    unify(static_cast<const SliceType *>(pattern)->element, static_cast<const SliceType *>(actual)->element, found);
                    return;
                case Type::Kind::Tuple: {
                    const auto &want = static_cast<const TupleType *>(pattern)->elements;
                    const auto &have = static_cast<const TupleType *>(actual)->elements;
                    for (std::size_t i = 0; i < want.size() && i < have.size(); ++i) unify(want[i], have[i], found);
                    return;
                }
                case Type::Kind::Struct: {
                    const auto *want = static_cast<const StructType *>(pattern);
                    const auto *have = static_cast<const StructType *>(actual);
                    if (&want->decl != &have->decl) return;
                    for (std::size_t i = 0; i < want->type_args.size() && i < have->type_args.size(); ++i)
                        unify(want->type_args[i], have->type_args[i], found);
                    return;
                }
                case Type::Kind::Function: {
                    const auto *want = static_cast<const FunctionType *>(pattern);
                    const auto *have = static_cast<const FunctionType *>(actual);
                    for (std::size_t i = 0; i < want->params.size() && i < have->params.size(); ++i)
                        unify(want->params[i], have->params[i], found);
                    unify(want->result, have->result, found);
                    return;
                }
                default:
                    return;
            }
        }

        std::string type_list(const std::vector<const Type *> &types) {
            std::string out;
            for (std::size_t i = 0; i < types.size(); ++i) out += (i > 0 ? ", " : "") + to_string(*types[i]);
            return out;
        }

        std::string param_list(const std::vector<ast::GenericParam> &params) {
            std::string out;
            for (std::size_t i = 0; i < params.size(); ++i) out += std::format("{}{}", i > 0 ? ", " : "", params[i].name);
            return out;
        }

        std::string param_list(const std::vector<const ast::GenericParam *> &params) {
            std::string out;
            for (std::size_t i = 0; i < params.size(); ++i) out += std::format("{}{}", i > 0 ? ", " : "", params[i]->name);
            return out;
        }
    } // namespace

    // A type parameter left without a type stays itself, so a part-worked-out type can be asked about
    const Type *Checker::substitute(const Type *type, const std::vector<const Type *> &args) {
        if (!contains_type_parameter(type)) return type;
        const auto put_in = [&](const Type *part) { return substitute(part, args); };

        switch (type->kind) {
            case Type::Kind::TypeParameter: {
                const std::size_t index = static_cast<const TypeParameterType *>(type)->index;
                return index < args.size() && args[index] ? args[index] : type;
            }
            case Type::Kind::Pointer: return types_.pointer_to(put_in(static_cast<const PointerType *>(type)->pointee));
            case Type::Kind::Slice: return types_.slice_of(put_in(static_cast<const SliceType *>(type)->element));
            case Type::Kind::Array: {
                const auto *array = static_cast<const ArrayType *>(type);
                return types_.array_of(put_in(array->element), array->length);
            }
            case Type::Kind::Tuple: {
                std::vector<const Type *> elements;
                for (const Type *element : static_cast<const TupleType *>(type)->elements) elements.push_back(put_in(element));
                return types_.tuple_of(std::move(elements));
            }
            case Type::Kind::Union: {
                std::vector<const Type *> parts;
                std::vector<const Type *> errors;
                for (const Type *part : static_cast<const UnionType *>(type)->parts) parts.push_back(put_in(part));
                for (const Type *error : static_cast<const UnionType *>(type)->errors) errors.push_back(put_in(error));
                return types_.union_of(parts, errors);
            }
            case Type::Kind::Struct: {
                const auto *structure = static_cast<const StructType *>(type);
                std::vector<const Type *> struct_args;
                for (const Type *arg : structure->type_args) struct_args.push_back(put_in(arg));
                return instance_of_struct(structure->decl, struct_args);
            }
            case Type::Kind::Function: {
                const auto *function = static_cast<const FunctionType *>(type);
                std::vector<const Type *> params;
                for (const Type *param : function->params) params.push_back(put_in(param));
                return types_.function(std::move(params), put_in(function->result), function->is_variadic, function->is_c_variadic);
            }
            default:
                return type;
        }
    }

    // Pair<i32, f64>, as written
    const Type *Checker::struct_instance(const ast::StructDecl &decl, const ast::NamedType &named) {
        const std::size_t wanted = decl.generic_params.size();
        if (named.generic_args.size() != wanted) {
            auto error = Diagnostic::error("type-count", wanted == 0 ? std::format("'{}' doesn't take types", decl.name)
                                                                     : std::format("'{}' takes {} type{}", decl.name, wanted,
                                                                                   wanted == 1 ? "" : "s"))
                             .primary(named.location)
                             .related(decl.name_location, "declared here");
            if (wanted > 0) error.suggest(std::format("give them all: {}<{}>", decl.name, param_list(decl.generic_params)));
            diags_.report(std::move(error));
            return types_.error();
        }

        std::vector<const Type *> args;
        for (const auto &arg : named.generic_args) {
            const Type *type = arg ? written_type(*arg) : types_.error();
            if (const auto found = facts_->written_types.find(arg.get()); arg && found != facts_->written_types.end()) type = found->second;
            if (is_error(type)) return type;
            args.push_back(type);
        }
        if (!check_bounds(decl.generic_params, decl.name, args, named.location)) return types_.error();
        return instance_of_struct(decl, args);
    }

    // Made once for each set of types: its fields are worked out with A and B standing for them
    const StructType *Checker::instance_of_struct(const ast::StructDecl &decl, const std::vector<const Type *> &args) {
        bool made = false;
        StructType *type = types_.struct_instance(decl, args, made);
        if (!made) return type;

        {
            const InFile in_file(*this, owner_of(decl));
            Scope generics(scope_);
            scope_ = &generics;
            declare_generic_params(generics, decl.generic_params, &args);
            for (const auto &field : decl.fields) {
                const Type *field_type = field.type ? resolve_type(*field.type) : types_.error();
                type->fields.push_back({.name = field.name, .type = field_type, .is_pub = field.is_pub, .location = field.location});
            }
        }

        // Box<T> holding a Box<T> is only known to never end once T is known
        if (contains_type_parameter(type)) return type;
        struct_instances_.push_back(type);
        for (const auto &field : type->fields) {
            std::unordered_set<const Type *> visited;
            if (!holds_by_value(field.type, type, visited)) continue;
            diags_.report(Diagnostic::error("contains-itself", std::format("'{}' contains itself", to_string(*type)))
                              .primary(field.location, std::format("so a '{}' would hold one forever", to_string(*type)))
                              .because("a struct holds its fields directly, so its size would never end")
                              .suggest("hold a pointer to it instead"));
            break;
        }
        return type;
    }

    const Type *Checker::generic_type_path(const ast::NameExpr &name, const ast::StructDecl &decl, std::string_view function) {
        const ast::FunctionDecl *method = nullptr;
        if (const auto methods = generic_methods_.find(&decl); methods != generic_methods_.end())
            for (const ast::FunctionDecl *candidate : methods->second)
                if (candidate->name == function) method = candidate;
        if (!method) {
            diags_.report(Diagnostic::error("unknown-member", std::format("'{}' has no function '{}'", decl.name, function))
                              .primary(name.span));
            return types_.error();
        }
        check_method_is_visible(*method, name.span);
        if (calling_ == &name) {
            generic_callee_ = method; // check_call works the types out
            return &function_type(*method);
        }
        diags_.report(Diagnostic::error("missing-types", std::format("'{}::{}' needs its types here", decl.name, function))
                          .primary(name.span)
                          .because(std::format("'{}' is generic, and it isn't called here, so nothing says what its types are", decl.name)));
        return types_.error();
    }

    // max used without being called needs its types written: max!<i32>
    const Type *Checker::generic_function_value(const ast::FunctionDecl &function, const ast::NameExpr &name) {
        if (!name.generic_args.empty()) {
            const auto args = written_type_args(name, function);
            if (!args || !check_bounds(function.generic_params, function.name, *args, name.location)) return types_.error();
            const Instance *instance = instantiate(function, *args, name.location);
            if (!instance) return types_.error();
            facts_->instances_called[&name] = instance;
            return instance->type;
        }
        if (calling_ == &name) {
            generic_callee_ = &function; // check_call works the types out from the arguments
            return &function_type(function);
        }

        diags_.report(Diagnostic::error("missing-types", std::format("'{}' needs its types here", function.name))
                          .primary(name.location)
                          .related(function.name_location, "it's generic")
                          .because("it isn't called here, so there are no arguments to work them out from")
                          .suggest(std::format("give them: {}!<{}>", function.name, param_list(function.generic_params))));
        return types_.error();
    }

    std::optional<std::vector<const Type *>> Checker::written_type_args(const ast::NameExpr &name, const ast::FunctionDecl &function) {
        const std::size_t wanted = function.generic_params.size();
        if (name.generic_args.size() != wanted) {
            diags_.report(Diagnostic::error("type-count", std::format("'{}' takes {} type{}, but got {}", function.name, wanted,
                                                                      wanted == 1 ? "" : "s", name.generic_args.size()))
                              .primary(name.span.length ? name.span : name.location)
                              .related(function.name_location, std::format("{}<{}>", function.name, param_list(function.generic_params))));
            return std::nullopt;
        }
        std::vector<const Type *> args;
        for (const auto &arg : name.generic_args) {
            const auto found = arg ? facts_->written_types.find(arg.get()) : facts_->written_types.end();
            if (found == facts_->written_types.end() || is_error(found->second)) return std::nullopt;
            args.push_back(found->second);
        }
        return args;
    }

    // max(3, 9): T is worked out from the arguments, then max<i32> is checked and called
    const Type *Checker::check_generic_call(const ast::CallExpr &call, const ast::NameExpr &name, const ast::FunctionDecl &function,
                                            const Type *expected) {
        const auto &generic = function_type(function);
        const auto generic_params = all_generic_params(function);
        std::string function_name;
        for (const std::string_view part : name.path) function_name += (function_name.empty() ? "" : "::") + std::string(part);
        report_argument_count(call, generic, 0, function.name_location);

        std::vector<const Type *> args(generic_params.size(), nullptr);
        // @List<Token>::new(): the struct's own types are written out, and come first
        if (name.owner) {
            const auto *owner = static_cast<const StructType *>(written_type(*name.owner));
            for (std::size_t i = 0; i < owner->type_args.size() && i < args.size(); ++i) args[i] = owner->type_args[i];
        }
        std::vector<const Type *> found = infer_type_args(call, generic, 0, args);
        const std::size_t fixed = generic.params.size() - (generic.is_variadic ? 1 : 0);

        if (std::ranges::any_of(found, [&](const Type *type) { return type && is_error(type); })) return types_.error();
        // var names @List<str> = List::new(): what it's stored as says the rest
        if (expected && !is_error(expected)) unify(generic.result, expected, args);
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (args[i]) continue;
            if (expected && is_error(expected)) return types_.error(); // what it's stored as is already wrong
            const std::string_view param = generic_params[i]->name;
            auto error = Diagnostic::error("cant-infer", std::format("can't work out '{}' for '{}'", param, function_name))
                             .primary(name.span.length ? name.span : name.location)
                             .because(call.args.empty() ? std::format("nothing passed to it says what '{}' is", param)
                                                        : std::format("none of the arguments say what '{}' is", param));
            if (generic_extends_.contains(&function))
                error.suggest(std::format("write the type where it's kept, as in @{}<{}>", name.path.front(),
                                          generic_params.size() == 1 ? "i32" : generic_params.size() == 2 ? "str, i32" : param_list(generic_params)));
            else
                error.suggest(std::format("give it: {}!<{}>(...)", function.name, param_list(generic_params)));
            diags_.report(std::move(error));
            return types_.error();
        }

        if (!check_function_bounds(function, function_name, args, name.location)) return types_.error();
        const Instance *instance = instantiate(function, args, name.location);
        if (!instance) return types_.error();
        facts_->instances_called[&name] = instance;
        facts_->expression_types[&name] = instance->type;

        // put(items, at, value) keeps the value, as storing it in a variable would
        const bool is_builtin = std::ranges::any_of(function.attributes, [](const auto &a) { return a.name == "builtin"; });
        if (is_builtin && function.name == "put" && call.args.size() == 3 && call.args[2]) note_stored(*call.args[2]);

        // each argument against what its parameter turned out to be
        for (std::size_t i = 0; i < call.args.size(); ++i) {
            const Type *wanted = nullptr;
            if (i < fixed) wanted = instance->type->params[i];
            else if (instance->type->is_variadic) wanted = static_cast<const SliceType *>(instance->type->params.back())->element;
            if (wanted && call.args[i]) require(*call.args[i], found[i], wanted);
        }
        return instance->type->result;
    }

    // Works out a generic function's types from its arguments, as T in max(3, 9), and gives the
    // arguments' types. first is the parameter the first argument goes to: 1 for a method, after self.
    std::vector<const Type *> Checker::infer_type_args(const ast::CallExpr &call, const FunctionType &generic, std::size_t first,
                                                       std::vector<const Type *> &args) {
        const std::size_t fixed = generic.params.size() - (generic.is_variadic ? 1 : 0);
        const auto param_for = [&](std::size_t i) -> const Type * {
            if (first + i < fixed) return generic.params[first + i];
            if (generic.is_variadic) return static_cast<const SliceType *>(generic.params.back())->element;
            return nullptr;
        };

        std::vector<const Type *> found(call.args.size(), nullptr);
        // Values with their own type go first, then float literals, so max(1, 2.5) makes T a
        // float and not an integer, then the other literals, then lambdas, which can then be
        // told what they take: xs.map(funct(x) = x * 2)
        const auto turn_of = [](const ast::Expr &arg) {
            if (arg.kind == ast::Expr::Kind::Lambda) return 3;
            if (!waits_for_other_arguments(arg)) return 0;
            const auto *minus = ast::as<ast::UnaryExpr>(&arg);
            const ast::Expr &literal = minus && minus->operand ? *minus->operand : arg;
            return literal.kind == ast::Expr::Kind::Float ? 1 : 2;
        };
        for (const int turn : {0, 1, 2, 3}) {
            for (std::size_t i = 0; i < call.args.size(); ++i) {
                if (!call.args[i] || turn_of(*call.args[i]) != turn) continue;
                const Type *param = param_for(i);
                const Type *expected = param ? substitute(param, args) : nullptr;
                // largest({3, 9, 2}): nothing else says what T is, so the numbers in the list do
                const auto *list = ast::as<ast::InitListExpr>(call.args[i].get());
                if (expected && contains_type_parameter(expected) && list && !list->type) {
                    if (const Type *element = literal_element_type(*list)) {
                        if (param->kind == Type::Kind::Slice) unify(param, types_.slice_of(element), args);
                        if (param->kind == Type::Kind::Array)
                            unify(param, types_.array_of(element, static_cast<const ArrayType *>(param)->length), args);
                        expected = substitute(param, args);
                    }
                }
                // a lambda takes what's known of it: funct(T) U with T known gives x its type
                if (expected && contains_type_parameter(expected) && turn != 3) expected = nullptr;
                found[i] = check_expression(*call.args[i], expected);
                if (param) unify(param, found[i], args);
            }
        }
        return found;
    }

    // What a list of literals holds: i32, or f64 if any has a point; str, rune or bool; or the type
    // written on each, as in {@Point { x: 1 }, @Point { x: 2 }}. Null for anything else, or a mix.
    const Type *Checker::literal_element_type(const ast::InitListExpr &list) {
        const Type *found = nullptr;
        bool any_float = false;
        for (const auto &element : list.elements) {
            if (!element.value || !element.field.empty()) return nullptr;
            const ast::Expr *value = element.value.get();
            if (const auto *minus = ast::as<ast::UnaryExpr>(value); minus && minus->op == TokenKind::Minus && minus->operand)
                value = minus->operand.get();
            const Type *type = nullptr;
            switch (value->kind) {
                case ast::Expr::Kind::Integer: type = types_.builtin("i32"); break;
                case ast::Expr::Kind::Float: type = types_.builtin("i32"); any_float = true; break;
                case ast::Expr::Kind::String: type = types_.str(); break;
                case ast::Expr::Kind::Char: type = types_.rune(); break;
                case ast::Expr::Kind::Bool: type = types_.bool_type(); break;
                case ast::Expr::Kind::InitList: {
                    const auto *inner = ast::as<ast::InitListExpr>(value);
                    if (!inner->type) return nullptr;
                    type = resolve_type_once(*inner->type);
                    break;
                }
                case ast::Expr::Kind::Construct: {
                    const auto *construct = ast::as<ast::ConstructExpr>(value);
                    if (!construct->type) return nullptr;
                    type = resolve_type_once(*construct->type);
                    break;
                }
                default: return nullptr;
            }
            if (is_error(type) || (found && found != type)) return nullptr;
            found = type;
        }
        if (found == types_.builtin("i32") && any_float) return types_.builtin("f64");
        return found;
    }

    bool Checker::check_bounds(const std::vector<ast::GenericParam> &params, std::string_view owner,
                               const std::vector<const Type *> &args, SourceLocation at, std::size_t first) {
        bool all_met = true;
        for (std::size_t p = 0; p < params.size() && first + p < args.size(); ++p) {
            const std::size_t i = first + p;
            const auto bounds = bounds_.find(&params[p]);
            if (bounds == bounds_.end()) continue;
            for (const ast::InterfaceDecl *interface : bounds->second) {
                if (implementations_.contains({args[i], interface})) continue;
                // total!<Shape>(...): a Shape is one, whatever it holds
                if (args[i]->kind == Type::Kind::Interface && &static_cast<const InterfaceType *>(args[i])->decl == interface) continue;
                // Map<K, V> inside extend Map<K: Key, V>: K is a Key there too
                if (args[i]->kind == Type::Kind::TypeParameter) {
                    const auto own = bounds_.find(&static_cast<const TypeParameterType *>(args[i])->param);
                    if (own != bounds_.end() && std::ranges::find(own->second, interface) != own->second.end()) continue;
                }
                const std::string type = to_string(*args[i]);
                // #(builtin) interface Key {}: the compiler knows which types are one
                const bool is_builtin = std::ranges::any_of(interface->attributes, [](const auto &a) { return a.name == "builtin"; });
                if (is_builtin) {
                    if (is_builtin_interface_met(*interface, args[i])) continue;
                    diags_.report(Diagnostic::error("missing-interface", std::format("a '{}' can't be a '{}'", type, interface->name))
                                      .primary(at, std::format("'{}' needs its {} to be one", owner, params[p].name))
                                      .because(builtin_interface_rule(*interface)));
                    all_met = false;
                    continue;
                }
                diags_.report(Diagnostic::error("missing-interface", std::format("'{}' isn't a '{}'", type, interface->name))
                                  .primary(at, std::format("'{}' needs its {} to be one", owner, params[p].name))
                                  .related(params[p].location, std::format("{}: {} asks for it here", params[p].name, interface->name))
                                  .suggest(std::format("implement it: extend {}: {} {{ ... }}", type, interface->name)));
                all_met = false;
            }
        }
        return all_met;
    }

    // Interfaces only the compiler can say a type has: Key, for what a Map can be looked up by
    bool Checker::is_builtin_interface_met(const ast::InterfaceDecl &interface, const Type *type) const {
        if (interface.name == "Key")
            return type->kind == Type::Kind::Integer || type->kind == Type::Kind::Bool || type->kind == Type::Kind::Rune ||
                   type->kind == Type::Kind::Enum || type->kind == Type::Kind::Str || type->kind == Type::Kind::Error;
        return false;
    }

    std::string Checker::builtin_interface_rule(const ast::InterfaceDecl &interface) const {
        if (interface.name == "Key") return "a key is a number, bool, rune, str or enum";
        return "this interface is one the compiler doesn't know";
    }

    // The function's body, checked with the types put in: once for each set of types, which
    // code generation then makes its own copy of
    const Instance *Checker::instantiate(const ast::FunctionDecl &function, const std::vector<const Type *> &args, SourceLocation at) {
        const auto key = std::make_pair(&function, args);
        if (const auto known = instance_keys_.find(key); known != instance_keys_.end()) {
            if (instances_being_inferred_.contains(known->second)) report_calls_itself(function);
            return known->second;
        }

        const std::string full_name = std::format("{}<{}>", function.name, type_list(args));
        if (instance_depth_ >= 64) {
            diags_.report(Diagnostic::error("endless-generic", std::format("'{}' keeps making itself with new types", function.name))
                              .primary(at, std::format("this needs {}", full_name))
                              .because("each version calls one with bigger types, so it would never stop"));
            return nullptr;
        }

        const auto *type = static_cast<const FunctionType *>(substitute(&function_type(function), args));
        Instance &instance = instances_.emplace_back(Instance{.decl = &function, .type_args = args, .type = type, .facts = {}});
        instance_keys_[key] = &instance; // before the body, so a call to itself finds it
        if (!function.body) return &instance;

        const std::size_t errors_before = diags_.error_count();
        Facts *outer_facts = std::exchange(facts_, &instance.facts);
        const Body outer_body = body_;
        ++instance_depth_;
        {
            const InFile in_file(*this, owner_of(function));
            Scope parameters(scope_);
            scope_ = &parameters;
            std::size_t first = 0;
            if (const auto extend = generic_extends_.find(&function); extend != generic_extends_.end()) {
                declare_generic_params(parameters, extend->second->generic_params, &args);
                first = extend->second->generic_params.size();
            }
            declare_generic_params(parameters, function.generic_params, &args, first);
            if (infers_result(function)) instances_being_inferred_.insert(&instance);
            const Type *result = check_function_body(function, *type, parameters);
            if (infers_result(function)) instance.type = types_.function(type->params, result, type->is_variadic, type->is_c_variadic);
            instances_being_inferred_.erase(&instance);
        }
        --instance_depth_;
        body_ = outer_body;
        facts_ = outer_facts;

        if (diags_.error_count() > errors_before) {
            diags_.report(Diagnostic{.severity = Severity::Note,
                                     .code = "generic",
                                     .message = std::format("those errors are in {}, made for this call", full_name)}
                              .primary(at));
        }
        return &instance;
    }

    // ---- interfaces -------------------------------------------------------------------------

    const ast::InterfaceDecl *Checker::interface_named(const ast::TypeExpr &type) {
        const auto *named = ast::as<ast::NamedType>(&type);
        if (!named) {
            diags_.report(Diagnostic::error("not-an-interface", "only an interface can go here").primary(type.location));
            return nullptr;
        }

        const Symbol *symbol = nullptr;
        if (named->path.size() == 1) {
            symbol = scope_->find(named->path[0]);
            if (!symbol) {
                report_unknown_type(*named);
                return nullptr;
            }
        } else if (named->path.size() == 2) {
            const ModuleMember member = find_in_module(named->path[0], named->path[1], named->location);
            if (!member.is_module) report_unknown_module(named->path[0], named->location);
            symbol = member.symbol;
            if (!symbol) return nullptr;
        } else {
            return nullptr;
        }

        if (symbol->kind == Symbol::Kind::Interface) return ast::as<ast::InterfaceDecl>(symbol->decl);
        diags_.report(Diagnostic::error("not-an-interface", std::format("'{}' isn't an interface", symbol->name))
                          .primary(named->location)
                          .related(symbol->location, "declared here")
                          .because("after the : comes what a type can do: an interface, such as Shape"));
        return nullptr;
    }

    // extend Circle: Shape has every function Shape asks for, each with the same parameters
    void Checker::check_implements(const ast::ExtendDecl &extend, const Type *self_type) {
        const ast::InterfaceDecl *interface = interface_named(*extend.interface);
        if (!interface || is_error(self_type)) return;
        implementations_.insert({self_type, interface});

        // how a function looks without its self: funct() f64
        const auto shape_of = [&](const ast::FunctionDecl &function) {
            const auto &type = function_type(function);
            std::vector<const Type *> params(type.params.begin() + (has_self(function) ? 1 : 0), type.params.end());
            return types_.function(std::move(params), type.result, type.is_variadic);
        };

        std::vector<std::string> missing;
        for (const auto &required : interface->functions) {
            if (!required) continue;
            const ast::FunctionDecl *method = nullptr;
            for (const auto &function : extend.functions)
                if (function && function->name == required->name) method = function.get();
            if (!method) {
                missing.push_back(std::format("'{}'", required->name));
                continue;
            }

            const bool same_self = has_self(*method) == has_self(*required) &&
                                   (!has_self(*method) || method->params.front().by_reference == required->params.front().by_reference);
            if (same_self && shape_of(*method) == shape_of(*required)) continue;
            diags_.report(Diagnostic::error("interface-mismatch",
                                            std::format("'{}' isn't the one '{}' asks for", method->name, interface->name))
                              .primary(method->name_location, std::format("this is {}", to_string(*shape_of(*method))))
                              .related(required->name_location, std::format("'{}' asks for {}", interface->name, to_string(*shape_of(*required))))
                              .because(same_self ? "the parameters and result have to be the same"
                                                 : "self has to be taken the same way: self, &self, or none"));
        }

        if (missing.empty()) return;
        std::string names;
        for (std::size_t i = 0; i < missing.size(); ++i)
            names += (i == 0 ? "" : i + 1 == missing.size() ? " and " : ", ") + missing[i];
        diags_.report(Diagnostic::error("missing-function", std::format("'{}' is missing {}, which '{}' needs", to_string(*self_type),
                                                                        names, interface->name))
                          .primary(extend.interface->location)
                          .related(interface->name_location, std::format("'{}' is declared here", interface->name))
                          .suggest(std::format("add {} to this extend block", names)));
    }

    // ---- what checking found ----------------------------------------------------------------------

    // what checking found so far, in the code being checked now, which may be a generic instance
    const Type *Checker::checked_type(const ast::Expr &expr) const {
        const auto found = facts_->expression_types.find(&expr);
        return found != facts_->expression_types.end() ? found->second : types_.error();
    }

    const Type *Checker::type_of(const ast::Expr &expr, const Instance *in) const {
        const auto &types = facts_for(in).expression_types;
        const auto found = types.find(&expr);
        return found != types.end() ? found->second : types_.error();
    }

    const Type *Checker::type_of(const ast::Decl &decl) const {
        if (const auto *structure = ast::as<ast::StructDecl>(&decl)) return struct_type(*structure);
        const auto found = decl_types_.find(&decl);
        return found != decl_types_.end() ? found->second : types_.error();
    }

    const Type *Checker::written_type(const ast::TypeExpr &type, const Instance *in) const {
        const auto &types = facts_for(in).written_types;
        const auto found = types.find(&type);
        return found != types.end() ? found->second : types_.error();
    }

    const Type *Checker::variable_type(const ast::Variable &variable, const Instance *in) const {
        const auto &types = facts_for(in).variable_types;
        const auto found = types.find(&variable);
        return found != types.end() ? found->second : types_.error();
    }

    std::optional<std::uint64_t> Checker::enum_value(const ast::Expr &expr, const Instance *in) const {
        const auto &values = facts_for(in).enum_values;
        const auto found = values.find(&expr);
        if (found == values.end()) return std::nullopt;
        return found->second;
    }

    bool Checker::owns_subject(const ast::SwitchExpr &switch_expr, const Instance *in) const {
        return facts_for(in).owned_subjects.contains(&switch_expr);
    }

    const Type *Checker::case_name_type(const ast::SwitchCase &arm, const Instance *in) const {
        const auto &names = facts_for(in).case_names;
        const auto found = names.find(&arm);
        return found != names.end() ? found->second : nullptr;
    }

    std::vector<Capture> Checker::captures(const ast::LambdaExpr &lambda, const Instance *in) const {
        const auto &all = facts_for(in).captures;
        const auto found = all.find(&lambda);
        return found != all.end() ? found->second : std::vector<Capture>{};
    }

    const Type *Checker::else_name_type(const ast::ElseExpr &else_expr, const Instance *in) const {
        const auto &names = facts_for(in).else_names;
        const auto found = names.find(&else_expr);
        return found != names.end() ? found->second : nullptr;
    }

    const Type *Checker::caught_by(const ast::ElseExpr &else_expr, const Instance *in) const {
        const auto &caught = facts_for(in).caught;
        const auto found = caught.find(&else_expr);
        return found != caught.end() ? found->second : nullptr;
    }

    LoopTypes Checker::loop_types(const ast::ForStmt &loop, const Instance *in) const {
        const auto &types = facts_for(in).loop_types;
        const auto found = types.find(&loop);
        return found != types.end() ? found->second : LoopTypes{.value = types_.error(), .position = types_.error()};
    }

    std::optional<LoopSource> Checker::index_source(const ast::IndexExpr &index, const Instance *in) const {
        const auto &sources = facts_for(in).index_sources;
        const auto found = sources.find(&index);
        if (found == sources.end()) return std::nullopt;
        return found->second;
    }

    std::optional<LoopSource> Checker::loop_source(const ast::ForStmt &loop, const Instance *in) const {
        const auto &sources = facts_for(in).loop_sources;
        const auto found = sources.find(&loop);
        if (found == sources.end()) return std::nullopt;
        return found->second;
    }

    const StructType *Checker::struct_type(const ast::StructDecl &decl) const {
        const auto found = struct_types_.find(&decl);
        return found != struct_types_.end() ? found->second : nullptr;
    }

    const ast::Decl *Checker::declaration_of(const ast::NameExpr &name, const Instance *in) const {
        const auto &declarations = facts_for(in).declarations;
        const auto found = declarations.find(&name);
        return found != declarations.end() ? found->second : nullptr;
    }

    const ast::FunctionDecl *Checker::method_called(const ast::CallExpr &call, const Instance *in) const {
        const auto &methods = facts_for(in).methods_called;
        const auto found = methods.find(&call);
        return found != methods.end() ? found->second : nullptr;
    }

    std::optional<Store> Checker::store_of(const ast::Expr &expr, const Instance *in) const {
        const auto &stores = facts_for(in).stores;
        const auto found = stores.find(&expr);
        if (found == stores.end()) return std::nullopt;
        return found->second;
    }

    bool Checker::is_temporary(const ast::Expr &expr, const Instance *in) const {
        return facts_for(in).temporaries.contains(&expr);
    }

    bool Checker::is_builtin_copy(const ast::CallExpr &call, const Instance *in) const {
        return facts_for(in).builtin_copies.contains(&call);
    }

    const Instance *Checker::instance_called(const ast::NameExpr &name, const Instance *in) const {
        const auto &instances = facts_for(in).instances_called;
        const auto found = instances.find(&name);
        return found != instances.end() ? found->second : nullptr;
    }
} // namespace eliz::sema
