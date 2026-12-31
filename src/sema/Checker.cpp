#include "sema/Checker.h"
#include "support/String.h"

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
        });

        in_every_file([&](const ast::Decl &decl) {
            if (const auto *alias = ast::as<ast::AliasDecl>(&decl); alias && alias->type) alias_type(*alias);
        });

        in_every_file([&](const ast::Decl &decl) {
            if (const auto *function = ast::as<ast::FunctionDecl>(&decl)) resolve_signature(*function, nullptr);

            if (const auto *extend = ast::as<ast::ExtendDecl>(&decl)) {
                const Type *self_type = extend->type ? resolve_type(*extend->type) : types_.error();
                if (extend->interface) resolve_type(*extend->interface);
                for (const auto &function : extend->functions) {
                    if (!function) continue;
                    resolve_signature(*function, self_type);
                    register_method(self_type, *function);
                }
            }

            if (const auto *interface = ast::as<ast::InterfaceDecl>(&decl)) {
                for (const auto &function : interface->functions)
                    if (function) resolve_signature(*function, types_.error()); // self's type depends on who implements it
            }
        });

        in_every_file([&](const ast::Decl &decl) {
            if (const auto *structure = ast::as<ast::StructDecl>(&decl)) check_contains_itself(*structure);
        });

        in_every_file([&](const ast::Decl &decl) {
            if (const auto *global = ast::as<ast::VarDecl>(&decl)) global_type(*global);
            if (const auto *alias = ast::as<ast::AliasDecl>(&decl); alias && alias->target) alias_value(*alias);
        });

        in_every_file([&](const ast::Decl &decl) {
            if (const auto *function = ast::as<ast::FunctionDecl>(&decl)) check_function(*function);

            if (const auto *extend = ast::as<ast::ExtendDecl>(&decl))
                for (const auto &function : extend->functions)
                    if (function) check_function(*function);
        });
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
            const bool is_type = decl && (decl->kind == ast::Decl::Kind::Struct || decl->kind == ast::Decl::Kind::Interface);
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
            return symbol.kind == Symbol::Kind::Struct || symbol.kind == Symbol::Kind::Alias;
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
        }
    }

    void Checker::declare_generic_params(Scope &scope, const std::vector<ast::GenericParam> &params) {
        for (const auto &param : params) {
            declare(scope, Symbol{.kind = Symbol::Kind::TypeParameter, .name = param.name, .location = param.location});
            for (const auto &constraint : param.constraints)
                if (constraint) resolve_type(*constraint);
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
        declare_generic_params(generics, function.generic_params);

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

        const Type *result = function.return_type ? resolve_type(*function.return_type) : types_.void_type();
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
        if (alias.type) type = resolve_type(*alias.type);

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
                if (!decl->generic_params.empty()) return types_.error(); // generics come later
                return struct_types_.at(decl);
            }
            case Symbol::Kind::Alias: {
                const auto *alias = ast::as<ast::AliasDecl>(symbol.decl);
                if (!alias->type) break; // alias print = io::println names a function
                return alias_type(*alias);
            }
            case Symbol::Kind::Interface:
            case Symbol::Kind::TypeParameter:
                return types_.error(); // interfaces as types, and generics, come later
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
            return symbol.kind == Symbol::Kind::Struct || symbol.kind == Symbol::Kind::Interface ||
                   symbol.kind == Symbol::Kind::TypeParameter ||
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
        }
        if (!type) type = types_.error(); // the parser already said it needs a type or a value

        globals_being_resolved_.erase(&global);

        decl_types_[&global] = type;
        return type;
    }

    // ---- functions and statements ------------------------------------------------------------------

    void Checker::check_function(const ast::FunctionDecl &function) {
        if (!function.body) return; // declared only, as with C functions
        const auto *type = static_cast<const FunctionType *>(decl_types_.at(&function));

        // The type parameters and parameters live in their own scope, around the body's block.
        // Their written types were already checked with the signature.
        Scope parameters(scope_);
        Scope *outer = scope_;
        scope_ = &parameters;

        for (const auto &generic : function.generic_params)
            declare(parameters, Symbol{.kind = Symbol::Kind::TypeParameter, .name = generic.name, .location = generic.location});
        for (std::size_t i = 0; i < function.params.size(); ++i) {
            const auto &param = function.params[i];
            declare(parameters, Symbol{.kind = Symbol::Kind::Parameter,
                                       .name = param.name,
                                       .location = param.name_location,
                                       .type = type->params[i]});
        }

        check_body(*function.body, type->result, function.return_type.get());

        if (!is_void(type->result) && !always_returns(*function.body)) {
            auto error = Diagnostic::error("missing-return",
                                           std::format("'{}' can reach its end without returning a value", function.name))
                             .primary(function.name_location);
            if (function.return_type)
                error.related(function.return_type->location, std::format("it returns '{}'", to_string(*type->result)));
            diags_.report(std::move(error.suggest("add a return at the end")));
        }

        scope_ = outer;
    }

    void Checker::check_body(const ast::Stmt &body, const Type *result, const ast::TypeExpr *written_result) {
        const Body outer = body_;
        body_ = Body{.result = result, .written_result = written_result, .loop_depth = 0};
        check_statement(body);
        body_ = outer;
    }

    bool Checker::always_returns(const ast::Stmt &stmt) const {
        switch (stmt.kind) {
            case ast::Stmt::Kind::Return:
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
            default:
                return false;
        }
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
            case ast::Stmt::Kind::Expr:
                check_child(ast::as<ast::ExprStmt>(&stmt)->expr);
                break;
            case ast::Stmt::Kind::Var:
                check_variable(ast::as<ast::VarStmt>(&stmt)->variable);
                break;
            case ast::Stmt::Kind::Assign:
                check_assign(*ast::as<ast::AssignStmt>(&stmt));
                break;
            case ast::Stmt::Kind::If: {
                const auto *if_stmt = ast::as<ast::IfStmt>(&stmt);
                check_condition(if_stmt->condition);
                if (if_stmt->then_branch) check_block(*if_stmt->then_branch);
                if (if_stmt->else_branch) check_statement(*if_stmt->else_branch);
                break;
            }
            case ast::Stmt::Kind::While: {
                const auto *while_stmt = ast::as<ast::WhileStmt>(&stmt);
                check_condition(while_stmt->condition);
                ++body_.loop_depth;
                if (while_stmt->body) check_block(*while_stmt->body);
                --body_.loop_depth;
                break;
            }
            case ast::Stmt::Kind::Return:
                check_return(*ast::as<ast::ReturnStmt>(&stmt));
                break;
            case ast::Stmt::Kind::Defer: {
                const auto &body = ast::as<ast::DeferStmt>(&stmt)->body;
                if (body) check_statement(*body);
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

        declare_local(Symbol{.kind = Symbol::Kind::Variable,
                             .name = variable.name,
                             .location = variable.name_location,
                             .type = type,
                             .is_const = variable.is_const});
    }

    void Checker::check_assign(const ast::AssignStmt &assign) {
        if (!assign.target || !assign.value) return;
        const Type *target = check_expression(*assign.target);
        const Type *value = check_expression(*assign.value, target);

        const Symbol *constant = nullptr;
        if (!is_assignable(*assign.target, &constant)) {
            auto error = Diagnostic::error("not-assignable", "can't assign to this").primary(assign.target->span);
            if (constant) {
                error = Diagnostic::error("assign-to-const", std::format("'{}' is a constant", constant->name))
                            .primary(assign.target->span, "so it can't change")
                            .related(constant->location, "declared with const here");
            } else {
                error.because("only variables, fields, array elements and *pointer can be assigned to");
            }
            diags_.report(std::move(error));
            return;
        }

        if (assign.op != TokenKind::Eq && !is_error(target) && !is_number(target)) {
            diags_.report(Diagnostic::error("bad-operand", std::format("'{}=' needs a number, but this is '{}'",
                                                                       eliz::to_string(assign.op), to_string(*target)))
                              .primary(assign.target->span));
            return;
        }
        require(*assign.value, value, target);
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
            return;
        }

        const std::optional<SourceLocation> written =
            body_.written_result ? std::optional(body_.written_result->location) : std::nullopt;

        if (!stmt.value) {
            if (is_void(body_.result) || is_error(body_.result)) return;
            auto error = Diagnostic::error("missing-value", std::format("this must return a '{}'", to_string(*body_.result)))
                             .primary(stmt.location);
            if (written) error.related(*written, "the return type");
            diags_.report(std::move(error));
            return;
        }

        if (is_void(body_.result)) {
            // `funct shout() = print("HEY")` hands back a call that gives nothing, which is fine
            const Type *value = check_expression(*stmt.value);
            if (is_void(value) || is_error(value)) return;
            diags_.report(Diagnostic::error("unexpected-value", "this function doesn't return a value")
                              .primary(stmt.value->span)
                              .suggest("give it a return type, as in funct name() @i32"));
            return;
        }
        const Type *value = check_expression(*stmt.value, body_.result);
        require(*stmt.value, value, body_.result, written);
    }

    // ---- expressions --------------------------------------------------------------------------

    const Type *Checker::check_expression(const ast::Expr &expr, const Type *expected) {
        const Type *type = check_by_kind(expr, expected);
        expression_types_[&expr] = type;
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
                return check_call(*ast::as<ast::CallExpr>(&expr));
            case ast::Expr::Kind::Member:
                return check_member(*ast::as<ast::MemberExpr>(&expr));
            case ast::Expr::Kind::Index:
                return check_index(*ast::as<ast::IndexExpr>(&expr));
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
        }
        return types_.error();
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

        // The code point in a character literal such as 'a', '\n' or 'é'; the text keeps its quotes.
        std::uint32_t rune_value(std::string_view text) {
            const std::string_view inside = text.substr(1, text.size() - 2);
            if (inside.size() == 2 && inside[0] == '\\') {
                switch (inside[1]) {
                    case 'n': return '\n';
                    case 't': return '\t';
                    case 'r': return '\r';
                    case '0': return 0;
                    default: return static_cast<unsigned char>(inside[1]); // \\ \' \"
                }
            }

            // UTF-8: the first byte says how many follow, and each one after it adds 6 bits
            const auto first = static_cast<unsigned char>(inside[0]);
            if (first < 0x80) return first;
            std::uint32_t value = 0;
            std::size_t following = 0;
            if ((first >> 5) == 0b110) {
                value = first & 0x1F;
                following = 1;
            } else if ((first >> 4) == 0b1110) {
                value = first & 0x0F;
                following = 2;
            } else {
                value = first & 0x07;
                following = 3;
            }
            for (std::size_t i = 1; i <= following && i < inside.size(); ++i)
                value = (value << 6) | (static_cast<unsigned char>(inside[i]) & 0x3F);
            return value;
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
            if (fits(rune_value(literal.text), false, integer)) return expected;
        }
        return types_.rune();
    }

    const Type *Checker::check_null(const ast::NullExpr &null, const Type *expected) {
        if (expected && (expected->kind == Type::Kind::Pointer || is_error(expected))) return expected;

        if (!expected) {
            diags_.report(Diagnostic::error("untyped-null", "can't tell what type 'null' is here")
                              .primary(null.span)
                              .because("null fits any pointer type, so something has to say which")
                              .suggest("give the variable a pointer type, as in var p @*u8 = null"));
            return types_.error();
        }
        diags_.report(Diagnostic::error("type-mismatch",
                                        std::format("'null' is only for pointers, not '{}'", to_string(*expected)))
                          .primary(null.span));
        return types_.error();
    }

    const Type *Checker::check_name(const ast::NameExpr &name) {
        for (const auto &arg : name.generic_args)
            if (arg) resolve_type(*arg); // max!<i32>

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
                if (outside_lambda) {
                    diags_.report(Diagnostic::error("lambda-capture",
                                                    std::format("a lambda can't use '{}' from the code around it", text))
                                      .primary(name.location)
                                      .related(symbol.location, "declared outside the lambda")
                                      .because("lambdas are plain functions for now: they can only use their own "
                                               "parameters, globals and other functions")
                                      .suggest(std::format("pass '{}' in as a parameter", text)));
                    return types_.error();
                }
                return symbol.type;
            case Symbol::Kind::Global:
                return global_type(*ast::as<ast::VarDecl>(symbol.decl));
            case Symbol::Kind::Function:
                return decl_types_.at(symbol.decl);
            case Symbol::Kind::Alias:
                if (const auto *alias = ast::as<ast::AliasDecl>(symbol.decl); !alias->type) return alias_value(*alias);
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
            expression_types_[unary.operand.get()] = type;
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
                if (!is_assignable(*unary.operand, nullptr) && !ast::as<ast::NameExpr>(unary.operand.get()))
                    return bad("'&' needs something stored in memory, such as a variable or a field");
                return types_.pointer_to(operand);
            default:
                return types_.error();
        }
    }

    namespace {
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
            for (const auto *side : {&binary.lhs, &binary.rhs}) {
                const Type *type = check_child(*side, types_.bool_type());
                if (*side && !is_error(type) && type != types_.bool_type())
                    diags_.report(Diagnostic::error("bad-operand", std::format("'{}' needs a 'bool' on each side, but this is '{}'",
                                                                               eliz::to_string(op), to_string(*type)))
                                      .primary((*side)->span)
                                      .related(binary.location, "this operator"));
            }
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

        // == and != also work on bools, runes, pointers and strings; everything else needs numbers
        const bool equality = op == TokenKind::EqEq || op == TokenKind::BangEq;
        if (equality && lhs == rhs) return types_.bool_type();
        if (equality && !is_number(lhs)) {
            diags_.report(Diagnostic::error("type-mismatch", std::format("can't compare '{}' with '{}'", to_string(*lhs),
                                                                         to_string(*rhs)))
                              .primary(binary.span)
                              .related(binary.location, "this comparison"));
            return types_.bool_type();
        }

        const bool needs_integers = op == TokenKind::Percent || op == TokenKind::Amp || op == TokenKind::Pipe ||
                                    op == TokenKind::Caret || op == TokenKind::LtLt || op == TokenKind::GtGt;
        for (const auto &[side, type] : {std::pair(binary.lhs.get(), lhs), std::pair(binary.rhs.get(), rhs)}) {
            const bool fine = needs_integers ? is_integer(type) : is_number(type);
            if (fine) continue;
            const std::string_view needs = needs_integers ? "integers" : "numbers";
            diags_.report(Diagnostic::error("bad-operand", std::format("'{}' needs {}, but this is '{}'", eliz::to_string(op),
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

    const Type *Checker::check_call(const ast::CallExpr &call) {
        // p.move(1, 2) calls a method; anything else is a value that should be a function
        const Type *callee = nullptr;
        if (const auto *member = ast::as<ast::MemberExpr>(call.callee.get())) {
            const Type *object = check_child(member->object);
            const Type *owner = object->kind == Type::Kind::Pointer ? static_cast<const PointerType *>(object)->pointee : object;
            if (const ast::FunctionDecl *method = find_method(owner, member->member)) {
                const Type *result = check_method_call(call, *member, object, *method);
                expression_types_[member] = decl_types_.at(method);
                return result;
            }
            callee = member_type(*member, object); // a field that holds a function
            expression_types_[member] = callee;
        } else {
            callee = check_child(call.callee);
        }

        if (is_error(callee)) {
            for (const auto &arg : call.args) check_child(arg); // still check what's inside them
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
        if (const auto *name = ast::as<ast::NameExpr>(call.callee.get()); name && name->path.size() == 1) {
            const Symbol *symbol = scope_->find(name->path[0]);
            if (symbol && symbol->kind == Symbol::Kind::Function) declared_at = symbol->location;
        }

        const auto *function = static_cast<const FunctionType *>(callee);
        check_arguments(call, *function, 0, declared_at);
        return function->result;
    }

    void Checker::check_arguments(const ast::CallExpr &call, const FunctionType &function, std::size_t first_param,
                                  std::optional<SourceLocation> declared_at) {
        const std::size_t variadic = function.is_variadic ? 1 : 0;
        const std::size_t fixed = function.params.size() - first_param - variadic;
        const bool takes_more = function.is_variadic || function.is_c_variadic;
        const bool too_few = call.args.size() < fixed;
        const bool too_many = call.args.size() > fixed && !takes_more;

        if (too_few || too_many) {
            const std::string_view at_least = takes_more ? "at least " : "";
            const std::string_view plural = fixed == 1 ? "" : "s";
            auto error = Diagnostic::error("argument-count", std::format("this takes {}{} argument{}, but got {}", at_least,
                                                                         fixed, plural, call.args.size()))
                             .primary(call.span);
            if (declared_at) error.related(*declared_at, "declared here");
            diags_.report(std::move(error));
        }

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
        return member_type(member, check_child(member.object));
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
        methods_[owner].push_back(&function);
    }

    const ast::FunctionDecl *Checker::find_method(const Type *owner, std::string_view name) const {
        const auto found = methods_.find(owner);
        if (found == methods_.end()) return nullptr;
        for (const ast::FunctionDecl *method : found->second)
            if (method->name == name) return method;
        return nullptr;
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
        } else if (candidates.empty()) {
            error.because(std::format("'{}' has no fields or functions at all", to_string(*owner)));
        }
        diags_.report(std::move(error));
    }

    const Type *Checker::check_method_call(const ast::CallExpr &call, const ast::MemberExpr &member, const Type *object,
                                           const ast::FunctionDecl &method) {
        const auto *function = static_cast<const FunctionType *>(decl_types_.at(&method));
        const Type *owner = object->kind == Type::Kind::Pointer ? static_cast<const PointerType *>(object)->pointee : object;
        check_method_is_visible(method, member.member_location);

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

    // a.move(1, 2), with move(&self, ...), changes a: so a must be a place that can change
    void Checker::check_self_can_change(const ast::MemberExpr &member, const ast::FunctionDecl &method) {
        const Symbol *constant = nullptr;
        if (is_assignable(*member.object, &constant)) return;

        const SourceLocation self = method.params.front().location;
        if (constant) {
            diags_.report(Diagnostic::error("assign-to-const", std::format("'{}' is a constant, but '{}' changes it",
                                                                           constant->name, method.name))
                              .primary(member.object->span)
                              .related(constant->location, "declared with const here")
                              .related(self, "&self: it changes the value it's called on"));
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
                if (!decl->generic_params.empty()) return types_.error(); // generics come later
                type = struct_types_.at(decl);
                break;
            }
            case Symbol::Kind::Alias: {
                const auto *alias = ast::as<ast::AliasDecl>(owner.decl);
                if (!alias->type) return types_.error(); // an alias of a module, which come with imports
                type = alias_type(*alias);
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

        if (const ast::FunctionDecl *method = find_method(type, function)) {
            check_method_is_visible(*method, name.span);
            return decl_types_.at(method);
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
            if (closest)
                error.related(closest->name_location, std::format("'{}' is declared here", closest->name))
                    .suggest(std::format("did you mean '{}'?", closest->name),
                             {{name.span, std::format("{}::{}", owner.name, closest->name)}});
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
            default:
                diags_.report(Diagnostic::error("not-indexable", std::format("'{}' can't be indexed with [...]", to_string(*object)))
                                  .primary(index.object->span)
                                  .because("only arrays, slices, pointers and strings can"));
                return types_.error();
        }
    }

    const Type *Checker::check_if_expression(const ast::IfExpr &if_expr, const Type *expected) {
        check_condition(if_expr.condition);
        const Type *then_type = check_child(if_expr.then_value, expected);
        const Type *else_expected = expected ? expected : then_type;
        const Type *else_type = check_child(if_expr.else_value, is_error(else_expected) ? nullptr : else_expected);

        if (is_error(then_type)) return else_type;
        if (if_expr.else_value) require(*if_expr.else_value, else_type, then_type, if_expr.then_value->span);
        return then_type;
    }

    const Type *Checker::check_tuple(const ast::TupleExpr &tuple, const Type *expected) {
        const TupleType *expected_tuple = nullptr;
        if (expected && expected->kind == Type::Kind::Tuple) expected_tuple = static_cast<const TupleType *>(expected);

        std::vector<const Type *> elements;
        for (std::size_t i = 0; i < tuple.elements.size(); ++i) {
            const Type *wanted = nullptr;
            if (expected_tuple && i < expected_tuple->elements.size()) wanted = expected_tuple->elements[i];
            elements.push_back(check_child(tuple.elements[i], wanted));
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

        const Type *type = construct.type ? resolve_type(*construct.type) : types_.error();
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

        // @str(p) reads a C string; on purpose, so no warning
        if (type == types_.str()) {
            if (construct.args.size() != 1) {
                wrong_count(1);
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
            const bool convertible = is_error(value) || (is_number(type) ? is_number(value) : value == type);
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
            }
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
        const Type *type = list.type ? resolve_type(*list.type) : expected;
        const auto check_elements_quietly = [&] {
            for (const auto &element : list.elements) check_child(element.value);
        };

        if (!type) {
            diags_.report(Diagnostic::error("untyped-list", "can't tell what this { ... } makes")
                              .primary(list.span)
                              .suggest("write the type before it, as in @Point { x: 1, y: 2 }"));
            check_elements_quietly();
            return types_.error();
        }
        if (is_error(type)) {
            check_elements_quietly();
            return type;
        }

        if (type->kind == Type::Kind::Struct) {
            check_can_build(static_cast<const StructType &>(*type), list.span);
            const auto &fields = static_cast<const StructType *>(type)->fields;
            const bool by_name = !list.elements.empty() && !list.elements[0].field.empty();
            std::unordered_set<std::string_view> given;

            for (std::size_t i = 0; i < list.elements.size(); ++i) {
                const auto &element = list.elements[i];
                const StructType::Field *field = nullptr;

                if (by_name) {
                    for (const auto &candidate : fields)
                        if (candidate.name == element.field) field = &candidate;
                    if (!field) {
                        auto unknown = Diagnostic::error("unknown-field", std::format("'{}' has no field '{}'",
                                                                                      to_string(*type), element.field))
                                           .primary(element.value ? element.value->span : list.span);
                        std::size_t best = max_typo_distance(element.field) + 1;
                        const StructType::Field *close = nullptr;
                        for (const auto &candidate : fields) {
                            const std::size_t distance = edit_distance(element.field, candidate.name);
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
            }

            if (!by_name && list.elements.size() > fields.size()) {
                diags_.report(Diagnostic::error("too-many-values", std::format("'{}' has {} fields, but got {} values",
                                                                               to_string(*type), fields.size(),
                                                                               list.elements.size()))
                                  .primary(list.span));
            }
            for (const auto &field : fields) {
                if (given.contains(field.name)) continue;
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
                if (element.value) require(*element.value, value, element_type);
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
            } else if (wanted && i < wanted->params.size()) {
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
        else if (wanted) result = wanted->result;
        else if (!lambda.has_expression_body) result = types_.void_type();

        const Body outer_body = body_;
        body_ = Body{.result = result, .written_result = lambda.return_type.get(), .loop_depth = 0};
        if (lambda.body) check_statement(*lambda.body);
        if (!body_.result) body_.result = types_.void_type();
        result = body_.result;
        body_ = outer_body;

        if (lambda.body && !is_void(result) && !is_error(result) && !always_returns(*lambda.body)) {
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
        diags_.report(std::move(mismatch));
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

    void Checker::warn_implicit_conversion(const ast::Expr &expr, const Type *from, const Type *to) {
        auto warning = Diagnostic::warning("implicit-conversion", std::format("'{}' is converted to '{}' here",
                                                                              to_string(*from), to_string(*to)))
                           .primary(expr.span, std::format("this is '{}'", to_string(*from)));
        if (may_lose_data(from, to))
            warning.because(std::format("a '{}' can't hold every '{}', so the value may change", to_string(*to),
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
                return is_variable;
            }
            case ast::Expr::Kind::Member: {
                // p.x = 1 changes p, unless p points to the struct: then it changes what p points to
                const auto &object = *ast::as<ast::MemberExpr>(&target)->object;
                if (type_of(object)->kind == Type::Kind::Pointer) return true;
                return is_assignable(object, constant);
            }
            case ast::Expr::Kind::Index: {
                // the same for a[0] = 1: slices and pointers point to their elements
                const auto &object = *ast::as<ast::IndexExpr>(&target)->object;
                const Type *type = type_of(object);
                if (type->kind == Type::Kind::Pointer || type->kind == Type::Kind::Slice) return true;
                return is_assignable(object, constant);
            }
            case ast::Expr::Kind::Unary:
                return ast::as<ast::UnaryExpr>(&target)->op == TokenKind::Star; // *p = 1
            default:
                return false;
        }
    }

    const Type *Checker::type_of(const ast::Expr &expr) const {
        const auto found = expression_types_.find(&expr);
        if (found == expression_types_.end()) return types_.error();
        return found->second;
    }
} // namespace eliz::sema
