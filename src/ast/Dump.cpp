#include "ast/Dump.h"
#include <format>
#include <functional>
#include <print>
#include <string>
#include <vector>

namespace eliz::ast {
    namespace {
        std::string join(const std::vector<std::string_view> &parts, std::string_view separator) {
            std::string text;
            for (std::size_t i = 0; i < parts.size(); i++) {
                if (i > 0) text += separator;
                text += parts[i];
            }
            return text;
        }

        // Types are short, so they're printed on one line: @*[4]Pair<i32, f64>
        std::string type_text(const TypeExpr *type);

        std::string type_list(const std::vector<Ptr<TypeExpr>> &types) {
            std::string text;
            for (std::size_t i = 0; i < types.size(); i++) {
                if (i > 0) text += ", ";
                text += type_text(types[i].get());
            }
            return text;
        }

        std::string type_text(const TypeExpr *type) {
            if (!type) return "<missing>";
            switch (type->kind) {
                case TypeExpr::Kind::Named: {
                    const auto &named = *as<NamedType>(type);
                    std::string text = join(named.path, "::");
                    if (!named.generic_args.empty()) text += "<" + type_list(named.generic_args) + ">";
                    return text;
                }
                case TypeExpr::Kind::Pointer: return "*" + type_text(as<PointerType>(type)->pointee.get());
                case TypeExpr::Kind::Array: {
                    const auto &array = *as<ArrayType>(type);
                    return std::format("[{}]{}", array.length, type_text(array.element.get()));
                }
                case TypeExpr::Kind::Slice: return "[]" + type_text(as<SliceType>(type)->element.get());
                case TypeExpr::Kind::Tuple: return "(" + type_list(as<TupleType>(type)->elements) + ")";
                case TypeExpr::Kind::Function: {
                    const auto &function = *as<FunctionType>(type);
                    std::string text = "funct(" + type_list(function.params) + ")";
                    if (function.result) text += " " + type_text(function.result.get());
                    return text;
                }
                case TypeExpr::Kind::Typeof: return "typeof(...)";
                case TypeExpr::Kind::Null: return "null";
                case TypeExpr::Kind::Optional: return "?" + type_text(as<OptionalType>(type)->value.get());
                case TypeExpr::Kind::Fails: {
                    const auto &failing = *as<FailsType>(type);
                    const std::string error = "fails " + type_text(failing.error.get());
                    return failing.value ? type_text(failing.value.get()) + " " + error : error;
                }
                case TypeExpr::Kind::Union: {
                    std::string text;
                    for (const auto &part : as<UnionType>(type)->parts) text += (text.empty() ? "" : " | ") + type_text(part.get());
                    return text;
                }
            }
            return "?";
        }

        std::string generics_text(const std::vector<GenericParam> &params) {
            if (params.empty()) return "";
            std::string text = "<";
            for (std::size_t i = 0; i < params.size(); i++) {
                if (i > 0) text += ", ";
                text += params[i].name;
                if (!params[i].constraints.empty()) text += ": " + type_list(params[i].constraints);
            }
            return text + ">";
        }

        // (a @i32, b) @bool: the parameter list and return type, for functions and lambdas
        std::string params_text(const std::vector<Param> &params, bool is_c_variadic, const TypeExpr *return_type) {
            std::string text = "(";
            for (std::size_t i = 0; i < params.size(); i++) {
                const Param &param = params[i];
                if (i > 0) text += ", ";
                if (param.is_self) {
                    text += param.by_reference ? "&self" : "self";
                } else if (!param.type) {
                    text += param.name; // a lambda's, typed by its context
                } else {
                    text += std::format("{} {}@{}", param.name, param.is_variadic ? "..." : "", type_text(param.type.get()));
                }
            }
            if (is_c_variadic) text += params.empty() ? "..." : ", ...";
            text += ")";
            if (return_type) text += " @" + type_text(return_type);
            return text;
        }

        std::string signature(const FunctionDecl &function) {
            return std::format("{}{}", function.name, generics_text(function.generic_params)) +
                   params_text(function.params, function.is_c_variadic, function.return_type.get());
        }

        class Printer {
        public:
            void file(const File &file, std::string_view file_name) {
                std::println("File {}{}", file_name, file.module_name.empty() ? "" : std::format(" (module {})", file.module_name));

                std::vector<Child> children;
                for (const auto &attribute : file.attributes) {
                    children.push_back([&](bool last) { this->attribute(attribute, last); });
                }
                for (const auto &import : file.imports) {
                    children.push_back([&](bool last) {
                        node(last, std::format("Import \"{}\"{}", import.path, import.alias.empty() ? "" : std::format(" as {}", import.alias)));
                    });
                }
                for (const auto &d : file.decls) {
                    children.push_back([&](bool last) { decl(d.get(), last); });
                }
                print_children(children);
            }

        private:
            using Child = std::function<void(bool last)>;
            std::string prefix_;

            // in quotes, with quotes, backslashes and line breaks escaped (std::format's {:?} isn't in GCC 14)
            static std::string quoted(std::string_view text) {
                std::string out = "\"";
                for (const char c : text) {
                    switch (c) {
                        case '"': out += "\\\""; break;
                        case '\\': out += "\\\\"; break;
                        case '\n': out += "\\n"; break;
                        case '\t': out += "\\t"; break;
                        default: out += c;
                    }
                }
                return out + "\"";
            }

            void print_children(const std::vector<Child> &children) {
                for (std::size_t i = 0; i < children.size(); i++) children[i](i + 1 == children.size());
            }

            // One line of the tree, then its children indented below it.
            void node(bool last, std::string_view text, const std::vector<Child> &children = {}) {
                std::println("{}{}{}", prefix_, last ? "└─ " : "├─ ", text);
                const std::string saved = prefix_;
                prefix_ += last ? "   " : "│  ";
                print_children(children);
                prefix_ = saved;
            }

            void attribute(const Attribute &attribute, bool last) {
                if (attribute.type) {
                    node(last, std::format("#({}: @{})", attribute.name, type_text(attribute.type.get())));
                } else if (attribute.value) {
                    node(last, std::format("#({}:)", attribute.name), {[&](bool l) { expr(attribute.value.get(), l); }});
                } else {
                    node(last, std::format("#({})", attribute.name));
                }
            }

            std::vector<Child> attribute_children(const Decl &d) {
                std::vector<Child> children;
                for (const auto &a : d.attributes) children.push_back([&](bool last) { attribute(a, last); });
                return children;
            }

            void decl(const Decl *d, bool last) {
                if (!d) return node(last, "<missing>");
                const std::string pub = d->is_pub ? "pub " : "";
                auto children = attribute_children(*d);

                switch (d->kind) {
                    case Decl::Kind::Function: {
                        const auto &function = *as<FunctionDecl>(d);
                        if (function.body) children.push_back([&](bool l) { stmt(function.body.get(), l); });
                        return node(last, pub + "Function " + signature(function) + (function.body ? "" : ";"), children);
                    }
                    case Decl::Kind::Struct: {
                        const auto &s = *as<StructDecl>(d);
                        for (const auto &field : s.fields) {
                            children.push_back([&](bool l) {
                                node(l, std::format("{}{} @{}", field.is_pub ? "pub " : "", field.name, type_text(field.type.get())));
                            });
                        }
                        return node(last, std::format("{}Struct {}{}{}", pub, s.name, generics_text(s.generic_params), s.is_opaque ? ";" : ""), children);
                    }
                    case Decl::Kind::Enum: {
                        const auto &e = *as<EnumDecl>(d);
                        for (const auto &member : e.members) {
                            const std::string tag = std::format("{} = ", member.name);
                            if (member.value) children.push_back([&, tag](bool l) { expr(member.value.get(), l, tag); });
                            else children.push_back([&](bool l) { node(l, std::string(member.name)); });
                        }
                        const std::string backing = e.backing ? " @" + type_text(e.backing.get()) : "";
                        return node(last, std::format("{}Enum {}{}", pub, e.name, backing), children);
                    }
                    case Decl::Kind::Interface: {
                        const auto &interface = *as<InterfaceDecl>(d);
                        for (const auto &f : interface.functions) children.push_back([&](bool l) { decl(f.get(), l); });
                        return node(last, std::format("{}Interface {}{}", pub, interface.name, generics_text(interface.generic_params)), children);
                    }
                    case Decl::Kind::Extend: {
                        const auto &extend = *as<ExtendDecl>(d);
                        for (const auto &f : extend.functions) children.push_back([&](bool l) { decl(f.get(), l); });
                        const std::string conformance = extend.interface ? ": " + type_text(extend.interface.get()) : "";
                        return node(last, "Extend " + type_text(extend.type.get()) + conformance, children);
                    }
                    case Decl::Kind::Alias: {
                        const auto &alias = *as<AliasDecl>(d);
                        const std::string target = alias.type ? "@" + type_text(alias.type.get())
                                                   : alias.target ? join(alias.target->path, "::")
                                                                  : "<missing>";
                        return node(last, std::format("{}Alias {} = {}", pub, alias.name, target), children);
                    }
                    case Decl::Kind::Var: {
                        const auto &var = *as<VarDecl>(d);
                        if (var.variable.value) children.push_back([&](bool l) { expr(var.variable.value.get(), l); });
                        return node(last, pub + variable_text(var.variable, var.variable.is_const ? "Const" : "Global"), children);
                    }
                }
            }

            static std::string variable_text(const Variable &variable, std::string_view keyword) {
                return std::format("{} {}{}", keyword, variable.name, variable.type ? " @" + type_text(variable.type.get()) : "");
            }

            void stmt(const Stmt *s, bool last) {
                if (!s) return node(last, "<missing>");
                switch (s->kind) {
                    case Stmt::Kind::Block: {
                        std::vector<Child> children;
                        for (const auto &c : as<BlockStmt>(s)->statements) children.push_back([&](bool l) { stmt(c.get(), l); });
                        return node(last, "Block", children);
                    }
                    case Stmt::Kind::Expr: return expr(as<ExprStmt>(s)->expr.get(), last);
                    case Stmt::Kind::Var: {
                        const auto &variable = as<VarStmt>(s)->variable;
                        std::vector<Child> children;
                        if (variable.value) children.push_back([&](bool l) { expr(variable.value.get(), l); });
                        return node(last, variable_text(variable, variable.is_const ? "Const" : "Var"), children);
                    }
                    case Stmt::Kind::Assign: {
                        const auto &assign = *as<AssignStmt>(s);
                        return node(last, std::format("Assign {}", spelling(assign.op)),
                                    {[&](bool l) { expr(assign.target.get(), l); }, [&](bool l) { expr(assign.value.get(), l); }});
                    }
                    case Stmt::Kind::If: {
                        const auto &i = *as<IfStmt>(s);
                        std::vector<Child> children{[&](bool l) { expr(i.condition.get(), l); },
                                                    [&](bool l) { stmt(i.then_branch.get(), l); }};
                        if (i.else_branch) children.push_back([&](bool l) { node(l, "Else", {[&](bool l2) { stmt(i.else_branch.get(), l2); }}); });
                        return node(last, "If", children);
                    }
                    case Stmt::Kind::While: {
                        const auto &w = *as<WhileStmt>(s);
                        return node(last, "While", {[&](bool l) { expr(w.condition.get(), l); }, [&](bool l) { stmt(w.body.get(), l); }});
                    }
                    case Stmt::Kind::Unpack: {
                        const auto &u = *as<UnpackStmt>(s);
                        std::string names;
                        for (const auto &variable : u.variables) names += (names.empty() ? "" : ", ") + std::string(variable.name);
                        const bool is_const = !u.variables.empty() && u.variables.front().is_const;
                        return node(last, std::format("{} ({})", is_const ? "Const" : "Var", names),
                                    {[&](bool l) { expr(u.value.get(), l); }});
                    }
                    case Stmt::Kind::For: {
                        const auto &f = *as<ForStmt>(s);
                        std::string names = f.index ? std::format("{}, ", f.index->name) : "";
                        std::string value(f.value.name);
                        if (!f.parts.empty()) {
                            value = "(";
                            for (std::size_t i = 0; i < f.parts.size(); ++i) value += std::format("{}{}", i ? ", " : "", f.parts[i].name);
                            value += ")";
                        }
                        names += std::format("{}{}", f.by_reference ? "&" : "", value);
                        std::vector<Child> children{[&](bool l) { expr(f.iterable.get(), l, f.is_range() ? "from: " : "in: "); }};
                        if (f.is_range())
                            children.push_back([&](bool l) { expr(f.range_end.get(), l, f.inclusive ? "to (inclusive): " : "to: "); });
                        if (f.step) children.push_back([&](bool l) { expr(f.step.get(), l, "by: "); });
                        children.push_back([&](bool l) { stmt(f.body.get(), l); });
                        return node(last, std::format("For {}", names), children);
                    }
                    case Stmt::Kind::Return: {
                        const auto &r = *as<ReturnStmt>(s);
                        if (!r.value) return node(last, "Return");
                        return node(last, "Return", {[&](bool l) { expr(r.value.get(), l); }});
                    }
                    case Stmt::Kind::Fail: return node(last, "Fail", {[&](bool l) { expr(as<FailStmt>(s)->error.get(), l); }});
                    case Stmt::Kind::Break: return node(last, "Break");
                    case Stmt::Kind::Continue: return node(last, "Continue");
                    case Stmt::Kind::Defer: return node(last, "Defer", {[&](bool l) { stmt(as<DeferStmt>(s)->body.get(), l); }});
                }
            }

            // tag goes in front of the line, for named initialiser fields: "x: Integer 3"
            void expr(const Expr *e, bool last, std::string_view tag = "") {
                if (!e) return node(last, std::format("{}<missing>", tag));
                const auto line = [&](std::string_view text, const std::vector<Child> &children = {}) {
                    node(last, std::format("{}{}", tag, text), children);
                };

                switch (e->kind) {
                    case Expr::Kind::Integer: return line(std::format("Integer {}", as<IntegerExpr>(e)->text));
                    case Expr::Kind::Float: return line(std::format("Float {}", as<FloatExpr>(e)->text));
                    case Expr::Kind::String: return line(std::format("String {}", as<StringExpr>(e)->text));
                    case Expr::Kind::Char: return line(std::format("Char {}", as<CharExpr>(e)->text));
                    case Expr::Kind::Bool: return line(as<BoolExpr>(e)->value ? "Bool true" : "Bool false");
                    case Expr::Kind::Null: return line("Null");
                    case Expr::Kind::Name: {
                        const auto &name = *as<NameExpr>(e);
                        std::string text = join(name.path, "::");
                        if (!name.generic_args.empty()) text += "!<" + type_list(name.generic_args) + ">";
                        return line("Name " + text);
                    }
                    case Expr::Kind::Unary: {
                        const auto &unary = *as<UnaryExpr>(e);
                        return line(std::format("Unary {}", spelling(unary.op)), {[&](bool l) { expr(unary.operand.get(), l); }});
                    }
                    case Expr::Kind::Binary: {
                        const auto &binary = *as<BinaryExpr>(e);
                        return line(std::format("Binary {}", spelling(binary.op)),
                                    {[&](bool l) { expr(binary.lhs.get(), l); }, [&](bool l) { expr(binary.rhs.get(), l); }});
                    }
                    case Expr::Kind::Call: {
                        const auto &call = *as<CallExpr>(e);
                        std::vector<Child> children;
                        std::string text = "Call";
                        if (const auto *callee = as<NameExpr>(call.callee.get()); callee && callee->generic_args.empty()) {
                            text += " " + join(callee->path, "::"); // the common case, on one line
                        } else {
                            children.push_back([&](bool l) { expr(call.callee.get(), l); });
                        }
                        for (const auto &arg : call.args) children.push_back([&](bool l) { expr(arg.get(), l); });
                        return line(text, children);
                    }
                    case Expr::Kind::Member: {
                        const auto &member = *as<MemberExpr>(e);
                        return line(std::format("Member .{}", member.member), {[&](bool l) { expr(member.object.get(), l); }});
                    }
                    case Expr::Kind::Index: {
                        const auto &index = *as<IndexExpr>(e);
                        return line("Index", {[&](bool l) { expr(index.object.get(), l); }, [&](bool l) { expr(index.index.get(), l); }});
                    }
                    case Expr::Kind::Slice: {
                        const auto &slice = *as<SliceExpr>(e);
                        return line(slice.inclusive ? "Slice ..=" : "Slice ..",
                                    {[&](bool l) { expr(slice.object.get(), l); }, [&](bool l) { expr(slice.from.get(), l, "from: "); },
                                     [&](bool l) { expr(slice.to.get(), l, "to: "); }});
                    }
                    case Expr::Kind::If: {
                        const auto &i = *as<IfExpr>(e);
                        return line("If", {[&](bool l) { expr(i.condition.get(), l, "condition: "); },
                                           [&](bool l) { expr(i.then_value.get(), l, "then: "); },
                                           [&](bool l) { expr(i.else_value.get(), l, "else: "); }});
                    }
                    case Expr::Kind::Try: return line("Try", {[&](bool l) { expr(as<TryExpr>(e)->value.get(), l); }});
                    case Expr::Kind::Is: {
                        const auto &is = *as<IsExpr>(e);
                        return line(std::format("Is {}", type_text(is.type.get())), {[&](bool l) { expr(is.value.get(), l); }});
                    }
                    case Expr::Kind::Else: {
                        const auto &fallback = *as<ElseExpr>(e);
                        std::vector<Child> children{[&](bool l) { expr(fallback.value.get(), l); }};
                        if (fallback.fallback) children.push_back([&](bool l) { expr(fallback.fallback.get(), l, "else: "); });
                        if (fallback.block) children.push_back([&](bool l) { stmt(fallback.block.get(), l); });
                        return line(fallback.name.empty() ? "Else" : std::format("Else as {}", fallback.name), children);
                    }
                    case Expr::Kind::Switch: {
                        const auto &s = *as<SwitchExpr>(e);
                        std::vector<Child> children{[&](bool l) { expr(s.subject.get(), l, "on: "); }};
                        for (const auto &arm : s.cases) {
                            children.push_back([&](bool l) {
                                std::vector<Child> parts;
                                for (const auto &pattern : arm.patterns) {
                                    parts.push_back([&](bool l2) { expr(pattern.value.get(), l2, pattern.range_end ? "from: " : ""); });
                                    if (pattern.range_end)
                                        parts.push_back([&](bool l2) { expr(pattern.range_end.get(), l2, pattern.inclusive ? "to (inclusive): " : "to: "); });
                                }
                                if (arm.value) parts.push_back([&](bool l2) { expr(arm.value.get(), l2, "= "); });
                                if (arm.body) parts.push_back([&](bool l2) { stmt(arm.body.get(), l2); });
                                const std::string label = arm.is_else() ? "Else" : arm.name.empty() ? "Case" : std::format("Case as {}", arm.name);
                                node(l, label, parts);
                            });
                        }
                        return line(s.is_statement ? "Switch" : "Switch (value)", children);
                    }
                    case Expr::Kind::Tuple: {
                        std::vector<Child> children;
                        for (const auto &element : as<TupleExpr>(e)->elements) children.push_back([&](bool l) { expr(element.get(), l); });
                        return line("Tuple", children);
                    }
                    case Expr::Kind::Construct: {
                        const auto &construct = *as<ConstructExpr>(e);
                        std::vector<Child> children;
                        for (const auto &arg : construct.args) children.push_back([&](bool l) { expr(arg.get(), l); });
                        return line("Construct @" + type_text(construct.type.get()), children);
                    }
                    case Expr::Kind::InitList: {
                        const auto &list = *as<InitListExpr>(e);
                        std::vector<Child> children;
                        for (const auto &element : list.elements) {
                            children.push_back([&](bool l) {
                                expr(element.value.get(), l, element.field.empty() ? "" : std::format("{}: ", element.field));
                            });
                        }
                        return line(list.type ? "Init @" + type_text(list.type.get()) : "Init", children);
                    }
                    case Expr::Kind::Sizeof: return line("Sizeof @" + type_text(as<SizeofExpr>(e)->type.get()));
                    case Expr::Kind::Format: {
                        std::vector<Child> children;
                        for (const auto &part : as<FormatExpr>(e)->parts) {
                            if (!part.value) {
                                const std::string text = "Text " + quoted(part.text);
                                children.push_back([&, text](bool l) { node(l, text); });
                                continue;
                            }
                            const std::string tag = part.decimals ? std::format(".{}: ", *part.decimals) : "";
                            children.push_back([&, tag](bool l) { expr(part.value.get(), l, tag); });
                        }
                        return line("Format", children);
                    }
                    case Expr::Kind::Lambda: {
                        const auto &lambda = *as<LambdaExpr>(e);
                        return line("Lambda funct" + params_text(lambda.params, false, lambda.return_type.get()),
                                    {[&](bool l) { stmt(lambda.body.get(), l); }});
                    }
                }
            }
        };
    } // namespace

    void dump(const File &file, std::string_view file_name) {
        Printer().file(file, file_name);
    }
} // namespace eliz::ast
