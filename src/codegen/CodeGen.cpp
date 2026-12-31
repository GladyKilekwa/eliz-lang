#include "codegen/CodeGen.h"
#include "lexer/Token.h"
#include <llvm/IR/MDBuilder.h>
#include <llvm/TargetParser/Host.h>
#include <llvm/TargetParser/Triple.h>
#include <algorithm>
#include <cstdlib>
#include <format>
#include <string>

namespace eliz::codegen {
    using sema::Type;

    namespace {
        // an enum is kept as its backing integer
        const Type &stored_as(const Type &type) {
            return type.kind == Type::Kind::Enum ? *static_cast<const sema::EnumType &>(type).backing : type;
        }

        bool is_integer_like(const Type &type) {
            return type.kind == Type::Kind::Integer || type.kind == Type::Kind::Rune || type.kind == Type::Kind::Enum;
        }

        // a rune is a code point, which is never negative
        bool is_signed(const Type &type) {
            const Type &stored = stored_as(type);
            return stored.kind == Type::Kind::Integer && static_cast<const sema::IntegerType &>(stored).is_signed;
        }

        unsigned bits_of(const Type &type) {
            if (type.kind == Type::Kind::Enum) return static_cast<const sema::EnumType &>(type).backing->bits;
            if (type.kind == Type::Kind::Integer) return static_cast<const sema::IntegerType &>(type).bits;
            if (type.kind == Type::Kind::Float) return static_cast<const sema::FloatType &>(type).bits;
            return 32; // rune
        }

        // The type two different numbers meet at, the same rule the checker uses: a float over an
        // integer, then the one with more bits.
        const Type &wider(const Type &a, const Type &b) {
            const bool a_float = a.kind == Type::Kind::Float;
            const bool b_float = b.kind == Type::Kind::Float;
            if (a_float != b_float) return a_float ? a : b;
            return bits_of(b) > bits_of(a) ? b : a;
        }

        bool contains_error(const Type &type) {
            switch (type.kind) {
                case Type::Kind::Error: return true;
                case Type::Kind::Pointer: return contains_error(*static_cast<const sema::PointerType &>(type).pointee);
                case Type::Kind::Array: return contains_error(*static_cast<const sema::ArrayType &>(type).element);
                case Type::Kind::Slice: return contains_error(*static_cast<const sema::SliceType &>(type).element);
                case Type::Kind::Tuple:
                    for (const Type *element : static_cast<const sema::TupleType &>(type).elements)
                        if (contains_error(*element)) return true;
                    return false;
                case Type::Kind::Function: {
                    const auto &function = static_cast<const sema::FunctionType &>(type);
                    for (const Type *param : function.params)
                        if (contains_error(*param)) return true;
                    return contains_error(*function.result);
                }
                default: return false;
            }
        }

        // A str's length has room to spare, so its top bit says whether the str owns its bytes
        // and frees them when it's dropped. Literals and text borrowed from C don't.
        constexpr std::uint64_t owned_bit = std::uint64_t{1} << 63;

        bool has_self(const ast::FunctionDecl &function) {
            return !function.params.empty() && function.params.front().is_self;
        }

        // x += 1 does what x + 1 does
        TokenKind operator_of_compound(TokenKind op) {
            switch (op) {
                case TokenKind::PlusEq: return TokenKind::Plus;
                case TokenKind::MinusEq: return TokenKind::Minus;
                case TokenKind::StarEq: return TokenKind::Star;
                case TokenKind::SlashEq: return TokenKind::Slash;
                case TokenKind::PercentEq: return TokenKind::Percent;
                case TokenKind::AmpEq: return TokenKind::Amp;
                case TokenKind::PipeEq: return TokenKind::Pipe;
                case TokenKind::CaretEq: return TokenKind::Caret;
                case TokenKind::LtLtEq: return TokenKind::LtLt;
                case TokenKind::GtGtEq: return TokenKind::GtGt;
                default: return op;
            }
        }

        std::size_t field_index(const sema::StructType &type, std::string_view name) {
            for (std::size_t i = 0; i < type.fields.size(); ++i)
                if (type.fields[i].name == name) return i;
            return 0; // the checker already made sure it's there
        }
    } // namespace

    CodeGen::CodeGen(llvm::LLVMContext &context, const llvm::DataLayout &layout, const sema::Checker &checker,
                     Diagnostics &diags)
        : context_(context), layout_(layout), checker_(checker), diags_(diags), builder_(context), types_(context, layout_) {}

    // ---- declarations -----------------------------------------------------------------------------

    std::unique_ptr<llvm::Module> CodeGen::generate(std::span<const sema::SourceUnit> units, const ast::File &entry,
                                                    const ast::File *runtime) {
        runtime_ = runtime;
        module_ = std::make_unique<llvm::Module>("program", context_);
        module_->setDataLayout(layout_);

        // Everything is declared first, so a function can call one that comes later. Names get
        // their module in front, io.println, so two modules can both have a println; the entry
        // file has no module, so it's app. A function without a body is from C and keeps its name.
        for (const auto &unit : units) {
            const std::string prefix = unit.ast->module_name.empty() ? "app." : std::format("{}.", unit.ast->module_name);
            for (const auto &decl : unit.ast->decls) {
                if (!decl) continue;
                if (const auto *function = ast::as<ast::FunctionDecl>(decl.get())) {
                    const bool is_builtin = std::ranges::any_of(function->attributes, [](const auto &a) { return a.name == "builtin"; });
                    const bool from_c = !function->body && !is_builtin;
                    std::string name = from_c ? std::string(function->name) : prefix + std::string(function->name);
                    // #(c_name: "exit"): C's exit, under another name in Eliz
                    for (const auto &attribute : function->attributes)
                        if (const auto *text = attribute.name == "c_name" ? ast::as<ast::StringExpr>(attribute.value.get()) : nullptr)
                            name = string_value(text->text);
                    if (can_generate(*function)) declare_function(*function, name);
                    name_prefixes_[function] = prefix;
                }
                if (const auto *extend = ast::as<ast::ExtendDecl>(decl.get())) {
                    const Type *owner = extend->type ? written_type(*extend->type) : nullptr;
                    if (!owner || contains_error(*owner)) continue; // a generic type: generics come later
                    for (const auto &method : extend->functions) {
                        if (method) name_prefixes_[method.get()] = prefix;
                        if (!method || !can_generate(*method)) continue;
                        declare_function(*method, std::format("{}{}.{}", prefix, sema::to_string(*owner), method->name));
                    }
                }
                if (const auto *global = ast::as<ast::VarDecl>(decl.get()))
                    declare_global(*global, prefix + std::string(global->name));
            }
        }

        // each generic function used, once for each set of types: app.max<i32>
        for (const sema::Instance &instance : checker_.instances()) {
            std::string types;
            for (const sema::Type *arg : instance.type_args) types += (types.empty() ? "" : ", ") + sema::to_string(*arg);
            // max<i32>, or for a method of a generic struct, Pair<i32, f64>.swap
            std::string name = std::format("{}{}<{}>", name_prefixes_[instance.decl], instance.decl->name, types);
            if (const ast::StructDecl *owner = checker_.owner_struct(*instance.decl))
                name = std::format("{}{}<{}>.{}", name_prefixes_[instance.decl], owner->name, types, instance.decl->name);
            instance_functions_[&instance] = llvm::Function::Create(types_.lower_function(*instance.type), llvm::Function::InternalLinkage,
                                                                    name, module_.get());
        }

        emit_global_initialisers(units);

        for (const auto &unit : units) {
            for (const auto &decl : unit.ast->decls) {
                if (const auto *function = ast::as<ast::FunctionDecl>(decl.get())) emit_function(*function);
                if (const auto *extend = ast::as<ast::ExtendDecl>(decl.get()))
                    for (const auto &method : extend->functions)
                        if (method) emit_function(*method);
            }
        }

        emit_instances();

        for (const auto &decl : entry.decls) {
            const auto *function = ast::as<ast::FunctionDecl>(decl.get());
            if (function && function->name == "main") emit_program_main(*function);
        }
        return std::move(module_);
    }

    // Generic functions, and anything using a generic type, aren't generated yet
    bool CodeGen::can_generate(const ast::FunctionDecl &function) const {
        if (checker_.is_generic(function)) return false;
        return !contains_error(*type_of(function));
    }

    void CodeGen::declare_function(const ast::FunctionDecl &function, std::string name) {
        const auto &type = static_cast<const sema::FunctionType &>(*type_of(function));
        // Ours are internal: one module holds the whole program, and nothing outside calls them.
        // C's are external, for the linker to find.
        const bool is_builtin = std::ranges::any_of(function.attributes, [](const auto &a) { return a.name == "builtin"; });
        const auto linkage = function.body || is_builtin ? llvm::Function::InternalLinkage : llvm::Function::ExternalLinkage;
        llvm::FunctionType *lowered = function.body || is_builtin ? types_.lower_function(type) : types_.lower_c_function(type);
        // two modules can both declare C's realloc; there's still only one
        if (linkage == llvm::Function::ExternalLinkage)
            if (llvm::Function *known = module_->getFunction(name); known && known->getFunctionType() == lowered) {
                functions_[&function] = known;
                return;
            }
        llvm::Function *made = llvm::Function::Create(lowered, linkage, name, module_.get());
        functions_[&function] = made;
        if (is_builtin) define_builtin(function, made);
    }

    void CodeGen::declare_global(const ast::VarDecl &global, std::string name) {
        llvm::Type *type = types_.lower(*variable_type(global.variable));
        globals_[&global] = new llvm::GlobalVariable(*module_, type, false, llvm::GlobalValue::InternalLinkage,
                                                     llvm::Constant::getNullValue(type), name);
    }

    // A global set to a value known now, such as 42 or "text", gets it in the program file itself.
    // Any other value is set by eliz.init, which runs before main.
    void CodeGen::emit_global_initialisers(std::span<const sema::SourceUnit> units) {
        globals_init_ = llvm::Function::Create(llvm::FunctionType::get(llvm::Type::getVoidTy(context_), false),
                                               llvm::Function::InternalLinkage, "eliz.init", module_.get());
        FunctionState state;
        begin_function(state, globals_init_, nullptr);

        for (const auto &unit : units) {
            for (const auto &decl : unit.ast->decls) {
                const auto *global = ast::as<ast::VarDecl>(decl.get());
                if (!global || !global->variable.value) continue;

                llvm::GlobalVariable *variable = globals_.at(global);
                const Type &type = *variable_type(global->variable);
                begin_temporaries();
                llvm::Value *value = emit_value_as(*global->variable.value, type);
                end_temporaries();
                if (auto *constant = llvm::dyn_cast<llvm::Constant>(value)) {
                    variable->setInitializer(constant);
                    variable->setConstant(global->variable.is_const);
                } else {
                    builder_.CreateStore(value, variable);
                }
            }
        }
        builder_.CreateRetVoid();
        current_ = nullptr;
    }

    void CodeGen::emit_function(const ast::FunctionDecl &function) {
        const auto found = functions_.find(&function);
        if (!function.body || found == functions_.end()) return;
        emit_body(function, found->second, static_cast<const sema::FunctionType &>(*type_of(function)));
    }

    // Each instance's body is generated with what the checker found for its types
    void CodeGen::emit_instances() {
        for (const auto &[instance, function] : instance_functions_) {
            if (!instance->decl->body) {
                define_builtin_instance(*instance, function);
                continue;
            }
            instance_ = instance;
            emit_body(*instance->decl, function, *instance->type);
            instance_ = nullptr;
        }
    }

    void CodeGen::emit_body(const ast::FunctionDecl &function, llvm::Function *into, const sema::FunctionType &type) {
        FunctionState state;
        begin_function(state, into, type.result);

        // each parameter is stored in a local, so it can be changed and have its address taken
        for (std::size_t i = 0; i < function.params.size(); ++i) {
            const auto &param = function.params[i];
            llvm::Argument *argument = into->getArg(static_cast<unsigned>(i));
            argument->setName(param.name);
            llvm::AllocaInst *address = create_local(argument->getType(), param.name);
            builder_.CreateStore(argument, address);
            declare_local(param.name, address, type.params[i]);
        }

        emit_statement(*function.body);
        finish_function();
        current_ = nullptr;
    }

    llvm::Function *CodeGen::instance_function(const ast::NameExpr &name) const {
        const sema::Instance *instance = checker_.instance_called(name, instance_);
        if (!instance) return nullptr;
        const auto found = instance_functions_.find(instance);
        return found != instance_functions_.end() ? found->second : nullptr;
    }

    // main(args @[]str): each of C's argv as a str, borrowing its text. args[0] is the program.
    llvm::Value *CodeGen::program_arguments(llvm::Value *count, llvm::Value *values) {
        auto *i64 = llvm::Type::getInt64Ty(context_);
        auto *pointer = llvm::PointerType::getUnqual(context_);
        llvm::Type *text_type = llvm::StructType::get(context_, {pointer, i64}); // a str
        llvm::Value *total = builder_.CreateZExt(count, i64);
        llvm::Value *texts = builder_.CreateAlloca(text_type, total, "args");

        llvm::Function *function = builder_.GetInsertBlock()->getParent();
        llvm::BasicBlock *entry = builder_.GetInsertBlock();
        auto *loop = llvm::BasicBlock::Create(context_, "arg", function);
        auto *body = llvm::BasicBlock::Create(context_, "arg_body", function);
        auto *done = llvm::BasicBlock::Create(context_, "args_done", function);
        builder_.CreateBr(loop);
        builder_.SetInsertPoint(loop);
        llvm::PHINode *at = builder_.CreatePHI(i64, 2, "at");
        at->addIncoming(builder_.getInt64(0), entry);
        builder_.CreateCondBr(builder_.CreateICmpULT(at, total), body, done);
        builder_.SetInsertPoint(body);
        llvm::Value *c_string = builder_.CreateLoad(pointer, builder_.CreateGEP(pointer, values, at));
        builder_.CreateStore(c_string_to_str(c_string), builder_.CreateGEP(text_type, texts, at));
        at->addIncoming(builder_.CreateAdd(at, builder_.getInt64(1)), builder_.GetInsertBlock());
        builder_.CreateBr(loop);
        builder_.SetInsertPoint(done);

        llvm::Value *slice = llvm::UndefValue::get(llvm::StructType::get(context_, {pointer, i64}));
        slice = builder_.CreateInsertValue(slice, texts, {0});
        return builder_.CreateInsertValue(slice, total, {1});
    }

    // The program's real main: run eliz.init, then the Eliz main, and give the system its exit code
    void CodeGen::emit_program_main(const ast::FunctionDecl &main) {
        const auto found = functions_.find(&main);
        if (found == functions_.end()) return;
        const auto &type = static_cast<const sema::FunctionType &>(*type_of(main));

        // main(), main(args @[]str), or C's main(argc @i32, argv @**u8)
        const bool takes_nothing = type.params.empty();
        const bool takes_c_arguments = type.params.size() == 2 && type.params[0]->kind == Type::Kind::Integer &&
                                       type.params[1]->kind == Type::Kind::Pointer;
        const bool takes_args = type.params.size() == 1 && type.params[0]->kind == Type::Kind::Slice &&
                                static_cast<const sema::SliceType *>(type.params[0])->element->kind == Type::Kind::Str;
        // main can fail: the error is shown, and the program exits with 1
        const auto *failing = type.result->kind == Type::Kind::Union ? static_cast<const sema::UnionType *>(type.result) : nullptr;
        const Type *value_part = type.result;
        if (failing) {
            value_part = nullptr;
            for (const Type *part : failing->parts)
                if (!failing->is_error_part(part)) value_part = value_part ? nullptr : part;
            if (failing->errors.empty()) value_part = nullptr;
        }
        const bool returns_number = value_part && value_part->kind == Type::Kind::Integer;
        if ((!takes_nothing && !takes_c_arguments && !takes_args) || !value_part ||
            (!returns_number && value_part->kind != Type::Kind::Void)) {
            diags_.report(Diagnostic::error("bad-main", "main can't be called by the system like this")
                              .primary(main.name_location)
                              .because("main takes nothing, args @[]str, or argc @i32 and argv @**u8, and returns nothing or an "
                                       "integer, and may fail")
                              .suggest("funct main() @i32 { ... }"));
            return;
        }

        auto *i32 = llvm::Type::getInt32Ty(context_);
        auto *pointer = llvm::PointerType::getUnqual(context_);
        auto *program_main = llvm::Function::Create(llvm::FunctionType::get(i32, {i32, pointer}, false),
                                                    llvm::Function::ExternalLinkage, "main", module_.get());
        builder_.SetInsertPoint(llvm::BasicBlock::Create(context_, "entry", program_main));
        builder_.CreateCall(globals_init_);

        std::vector<llvm::Value *> args;
        if (takes_c_arguments) {
            args.push_back(builder_.CreateIntCast(program_main->getArg(0), types_.lower(*type.params[0]), true));
            args.push_back(program_main->getArg(1));
        }
        if (takes_args) args.push_back(program_arguments(program_main->getArg(0), program_main->getArg(1)));
        llvm::Value *result = builder_.CreateCall(found->second, args);
        if (failing) {
            auto *i64 = llvm::Type::getInt64Ty(context_);
            auto *done = llvm::BasicBlock::Create(context_, "done", program_main);
            llvm::SwitchInst *pick = builder_.CreateSwitch(builder_.CreateExtractValue(result, 0), done);
            for (std::size_t i = 0; i < failing->parts.size(); ++i) {
                if (!failing->is_error_part(failing->parts[i])) continue;
                auto *block = llvm::BasicBlock::Create(context_, "failed", program_main);
                pick->addCase(builder_.getInt32(static_cast<std::uint32_t>(i)), block);
                builder_.SetInsertPoint(block);
                const std::string message = std::format("error: main failed with {}\n", sema::to_string(*failing->parts[i]));
                llvm::Value *text = builder_.CreateGlobalString(message, "failure", 0, module_.get());
                builder_.CreateCall(c_function("write", i64, {i32, pointer, i64}),
                                    {builder_.getInt32(2), text, builder_.getInt64(message.size())});
                builder_.CreateRet(builder_.getInt32(1));
            }
            builder_.SetInsertPoint(done);
            if (returns_number) {
                llvm::AllocaInst *held = builder_.CreateAlloca(result->getType());
                builder_.CreateStore(result, held);
                result = builder_.CreateLoad(types_.lower(*value_part), builder_.CreateStructGEP(result->getType(), held, 1));
            }
        }
        builder_.CreateRet(returns_number ? builder_.CreateIntCast(result, i32, is_signed(*value_part))
                                          : llvm::ConstantInt::get(i32, 0));
    }

    // ---- functions and statements -----------------------------------------------------------------

    void CodeGen::begin_function(FunctionState &state, llvm::Function *function, const Type *result) {
        state.function = function;
        state.result = result;
        state.scopes.emplace_back(); // the parameters'
        current_ = &state;
        builder_.SetInsertPoint(llvm::BasicBlock::Create(context_, "entry", function));
    }

    // Falling off the end returns nothing. In a function that returns a value, the checker made
    // sure the end can't be reached, such as after `while true`.
    void CodeGen::finish_function() {
        if (!block_is_open()) return;
        const bool returns_nothing = !current_->result || current_->result->kind == Type::Kind::Void;
        if (returns_nothing) builder_.CreateRetVoid();
        else if (gives_nothing()) builder_.CreateRet(succeeded(static_cast<const sema::UnionType &>(*current_->result)));
        else builder_.CreateUnreachable();
    }

    bool CodeGen::gives_nothing() const {
        if (!current_->result || current_->result->kind != Type::Kind::Union) return false;
        const auto &type = static_cast<const sema::UnionType &>(*current_->result);
        return std::ranges::all_of(type.parts, [&](const Type *part) { return part->kind == Type::Kind::Void || type.is_error_part(part); });
    }

    // Every local is made at the start of the function, where LLVM can best turn it into a register
    llvm::AllocaInst *CodeGen::create_local(llvm::Type *type, std::string_view name) {
        llvm::BasicBlock &entry = current_->function->getEntryBlock();
        llvm::IRBuilder<> at_start(&entry, entry.begin());
        return at_start.CreateAlloca(type, nullptr, name);
    }

    void CodeGen::declare_local(std::string_view name, llvm::Value *address, const Type *type) {
        current_->scopes.back().locals[name] = Local{.address = address, .type = type};
    }

    const CodeGen::Local *CodeGen::find_local(std::string_view name) const {
        for (auto scope = current_->scopes.rbegin(); scope != current_->scopes.rend(); ++scope) {
            const auto found = scope->locals.find(name);
            if (found != scope->locals.end()) return &found->second;
        }
        return nullptr;
    }

    bool CodeGen::block_is_open() const {
        const llvm::BasicBlock *block = builder_.GetInsertBlock();
        return block->empty() || !block->back().isTerminator();
    }

    void CodeGen::emit_statement(const ast::Stmt &stmt) {
        switch (stmt.kind) {
            case ast::Stmt::Kind::Block:
                emit_block(*ast::as<ast::BlockStmt>(&stmt));
                break;
            case ast::Stmt::Kind::Expr:
                begin_temporaries();
                if (const auto &expr = ast::as<ast::ExprStmt>(&stmt)->expr) emit_value(*expr);
                end_temporaries();
                break;
            case ast::Stmt::Kind::Var:
                begin_temporaries();
                emit_variable(ast::as<ast::VarStmt>(&stmt)->variable);
                end_temporaries();
                break;
            case ast::Stmt::Kind::Assign:
                begin_temporaries();
                emit_assign(*ast::as<ast::AssignStmt>(&stmt));
                end_temporaries();
                break;
            case ast::Stmt::Kind::If:
                emit_if(*ast::as<ast::IfStmt>(&stmt));
                break;
            case ast::Stmt::Kind::While:
                emit_while(*ast::as<ast::WhileStmt>(&stmt));
                break;
            case ast::Stmt::Kind::Unpack:
                begin_temporaries();
                emit_unpack(*ast::as<ast::UnpackStmt>(&stmt));
                end_temporaries();
                break;
            case ast::Stmt::Kind::For: {
                const auto &loop = *ast::as<ast::ForStmt>(&stmt);
                if (loop.is_range()) {
                    emit_range_loop(loop);
                    break;
                }
                // what the list is made from, as in for x in names().all(), lasts until the loop ends
                current_->scopes.emplace_back();
                emit_list_loop(loop);
                if (block_is_open()) run_cleanups_down_to(current_->scopes.size() - 1);
                current_->scopes.pop_back();
                break;
            }
            case ast::Stmt::Kind::Return:
                emit_return(*ast::as<ast::ReturnStmt>(&stmt));
                break;
            case ast::Stmt::Kind::Fail:
                emit_fail(*ast::as<ast::FailStmt>(&stmt));
                break;
            case ast::Stmt::Kind::Defer:
                if (const auto &body = ast::as<ast::DeferStmt>(&stmt)->body) current_->scopes.back().cleanups.push_back(Cleanup{.defer = body.get()});
                break;
            case ast::Stmt::Kind::Break:
            case ast::Stmt::Kind::Continue: {
                const Loop &loop = current_->loops.back();
                run_cleanups_down_to(loop.scope_depth);
                const bool is_break = stmt.kind == ast::Stmt::Kind::Break;
                builder_.CreateBr(is_break ? loop.break_to : loop.continue_to);
                break;
            }
        }
    }

    void CodeGen::emit_block(const ast::BlockStmt &block) {
        current_->scopes.emplace_back();
        for (const auto &stmt : block.statements) {
            if (!block_is_open()) break; // after a return or break, nothing can run
            if (stmt) emit_statement(*stmt);
        }
        if (block_is_open()) run_cleanups_down_to(current_->scopes.size() - 1);
        current_->scopes.pop_back();
    }

    // Cleanups run last first, from the innermost scope out: a variable is dropped before the
    // ones declared above it. They're copied first: running a defer can add scopes of its own.
    void CodeGen::run_cleanups_down_to(std::size_t depth) {
        for (std::size_t scope = current_->scopes.size(); scope > depth; --scope) {
            const std::vector<Cleanup> cleanups = current_->scopes[scope - 1].cleanups;
            for (auto cleanup = cleanups.rbegin(); cleanup != cleanups.rend(); ++cleanup) {
                if (!block_is_open()) return;
                if (cleanup->defer) emit_statement(*cleanup->defer);
                else drop(cleanup->address, *cleanup->type);
            }
        }
    }

    void CodeGen::begin_temporaries() {
        current_->temporaries.emplace_back();
    }

    void CodeGen::end_temporaries() {
        const std::vector<Temporary> made = std::move(current_->temporaries.back());
        current_->temporaries.pop_back();
        if (!block_is_open()) return;
        for (auto temporary = made.rbegin(); temporary != made.rend(); ++temporary) drop(temporary->address, *temporary->type);
    }

    // The temporaries made since begin_temporaries, dropped when the scope ends instead
    void CodeGen::keep_temporaries() {
        std::vector<Temporary> made = std::move(current_->temporaries.back());
        current_->temporaries.pop_back();
        for (const Temporary &temporary : made)
            current_->scopes.back().cleanups.push_back(Cleanup{.address = temporary.address, .type = temporary.type});
    }

    void CodeGen::emit_variable(const ast::Variable &variable) {
        const Type &type = *variable_type(variable);
        llvm::Type *lowered = types_.lower(type);
        llvm::AllocaInst *address = create_local(lowered, variable.name);

        // the value first: in var x = x + 1, the x on the right is the one from outside
        llvm::Value *value = variable.value ? emit_value_as(*variable.value, type) : llvm::Constant::getNullValue(lowered);
        builder_.CreateStore(value, address);
        if (ast::is_skipped(variable)) { // const _ = save(): dropped straight away
            if (checker_.needs_drop(&type)) drop(address, type);
            return;
        }
        declare_local(variable.name, address, &type);
        if (checker_.needs_drop(&type)) current_->scopes.back().cleanups.push_back(Cleanup{.address = address, .type = &type});
    }

    // Each part goes into its own variable; a part skipped with _ is dropped straight away
    void CodeGen::emit_unpack(const ast::UnpackStmt &unpack) {
        const auto &tuple_type = static_cast<const sema::TupleType &>(*type_of(*unpack.value));
        llvm::Value *tuple = emit_value(*unpack.value);
        for (std::size_t i = 0; i < unpack.variables.size(); ++i) {
            const ast::Variable &variable = unpack.variables[i];
            const Type &type = *tuple_type.elements[i];
            llvm::Value *part = builder_.CreateExtractValue(tuple, static_cast<unsigned>(i));

            llvm::AllocaInst *address = create_local(part->getType(), ast::is_skipped(variable) ? "skipped" : variable.name);
            builder_.CreateStore(part, address);
            if (ast::is_skipped(variable)) {
                if (checker_.needs_drop(&type)) drop(address, type);
                continue;
            }
            declare_local(variable.name, address, &type);
            if (checker_.needs_drop(&type)) current_->scopes.back().cleanups.push_back(Cleanup{.address = address, .type = &type});
        }
    }

    void CodeGen::emit_assign(const ast::AssignStmt &assign) {
        const Type &type = *type_of(*assign.target);
        llvm::Value *address = emit_address(*assign.target);
        llvm::Value *value = emit_value_as(*assign.value, type);

        if (assign.op == TokenKind::PlusEq && type.kind == Type::Kind::Str) {
            // text += more: new text from both, then the old text is dropped
            llvm::Function *finish = builder_method("finish");
            if (!finish) return;
            llvm::Value *old = builder_.CreateLoad(types_.lower(type), address);
            llvm::Type *builder_type = finish->getArg(0)->getType();
            llvm::AllocaInst *text_builder = create_local(builder_type, "joined");
            builder_.CreateStore(llvm::Constant::getNullValue(builder_type), text_builder);
            builder_.CreateCall(builder_method("add"), {text_builder, old});
            builder_.CreateCall(builder_method("add"), {text_builder, value});
            llvm::Value *joined = builder_.CreateCall(finish, {builder_.CreateLoad(builder_type, text_builder)});
            drop(address, type);
            builder_.CreateStore(joined, address);
            return;
        }
        if (assign.op != TokenKind::Eq) {
            llvm::Value *old = builder_.CreateLoad(types_.lower(type), address);
            check_divisor(operator_of_compound(assign.op), value, type, assign.value->location);
            value = emit_arithmetic(operator_of_compound(assign.op), old, value, type);
        } else if (checker_.needs_drop(&type)) {
            drop(address, type); // after the new value, which may have been made from the old one: s = f"{s}!"
        }
        builder_.CreateStore(value, address);
    }

    void CodeGen::emit_if(const ast::IfStmt &if_stmt) {
        begin_temporaries();
        llvm::Value *condition = emit_value(*if_stmt.condition);
        end_temporaries();
        auto *then_block = llvm::BasicBlock::Create(context_, "then", current_->function);
        auto *else_block = if_stmt.else_branch ? llvm::BasicBlock::Create(context_, "else", current_->function) : nullptr;
        auto *after = llvm::BasicBlock::Create(context_, "after_if", current_->function);
        builder_.CreateCondBr(condition, then_block, else_block ? else_block : after);

        builder_.SetInsertPoint(then_block);
        if (if_stmt.then_branch) emit_block(*if_stmt.then_branch);
        if (block_is_open()) builder_.CreateBr(after);

        if (else_block) {
            builder_.SetInsertPoint(else_block);
            emit_statement(*if_stmt.else_branch);
            if (block_is_open()) builder_.CreateBr(after);
        }
        builder_.SetInsertPoint(after);
    }

    void CodeGen::emit_while(const ast::WhileStmt &while_stmt) {
        auto *check = llvm::BasicBlock::Create(context_, "while", current_->function);
        auto *body = llvm::BasicBlock::Create(context_, "loop", current_->function);
        auto *after = llvm::BasicBlock::Create(context_, "after_while", current_->function);

        builder_.CreateBr(check);
        builder_.SetInsertPoint(check);
        begin_temporaries();
        llvm::Value *condition = emit_value(*while_stmt.condition);
        end_temporaries();
        builder_.CreateCondBr(condition, body, after);

        builder_.SetInsertPoint(body);
        current_->loops.push_back(Loop{.continue_to = check, .break_to = after, .scope_depth = current_->scopes.size()});
        if (while_stmt.body) emit_block(*while_stmt.body);
        current_->loops.pop_back();
        if (block_is_open()) builder_.CreateBr(check);

        builder_.SetInsertPoint(after);
    }

    // for i in start..end by step. Before each step the loop checks how far is left to go, rather
    // than stepping and comparing, so 0..=255 on a u8 ends instead of wrapping round to 0.
    void CodeGen::emit_range_loop(const ast::ForStmt &loop) {
        const Type &type = *loop_types(loop).value;
        llvm::Type *lowered = types_.lower(type);

        begin_temporaries();
        llvm::Value *start = emit_value_as(*loop.iterable, type);
        llvm::Value *end = emit_value_as(*loop.range_end, type);
        llvm::Value *step = loop.step ? emit_value_as(*loop.step, type) : llvm::ConstantInt::get(lowered, 1);
        end_temporaries();

        llvm::AllocaInst *counter = create_local(lowered, loop.value.name);
        builder_.CreateStore(start, counter);

        // a negative step counts down; an unsigned one can't be negative
        llvm::Value *zero = llvm::ConstantInt::get(lowered, 0);
        llvm::Value *up = is_signed(type) ? builder_.CreateICmpSGT(step, zero) : builder_.getTrue();

        auto *body = llvm::BasicBlock::Create(context_, "for", current_->function);
        auto *next = llvm::BasicBlock::Create(context_, "for_next", current_->function);
        auto *advance = llvm::BasicBlock::Create(context_, "for_step", current_->function);
        auto *after = llvm::BasicBlock::Create(context_, "after_for", current_->function);

        // does the range have a first number at all?
        const bool is_signed_type = is_signed(type);
        llvm::Value *below = loop.inclusive ? (is_signed_type ? builder_.CreateICmpSLE(start, end) : builder_.CreateICmpULE(start, end))
                                            : (is_signed_type ? builder_.CreateICmpSLT(start, end) : builder_.CreateICmpULT(start, end));
        llvm::Value *above = loop.inclusive ? (is_signed_type ? builder_.CreateICmpSGE(start, end) : builder_.CreateICmpUGE(start, end))
                                            : (is_signed_type ? builder_.CreateICmpSGT(start, end) : builder_.CreateICmpUGT(start, end));
        builder_.CreateCondBr(builder_.CreateSelect(up, below, above), body, after);

        builder_.SetInsertPoint(body);
        emit_loop_body(loop, next, after, counter, nullptr);

        // is the next number still in the range? What's left and the step's size are both
        // unsigned, so neither can overflow
        builder_.SetInsertPoint(next);
        llvm::Value *current = builder_.CreateLoad(lowered, counter);
        llvm::Value *left = builder_.CreateSelect(up, builder_.CreateSub(end, current), builder_.CreateSub(current, end));
        llvm::Value *size = builder_.CreateSelect(up, step, builder_.CreateNeg(step));
        llvm::Value *done = loop.inclusive ? builder_.CreateICmpULT(left, size) : builder_.CreateICmpULE(left, size);
        builder_.CreateCondBr(done, after, advance);

        builder_.SetInsertPoint(advance);
        builder_.CreateStore(builder_.CreateAdd(current, step), counter);
        builder_.CreateBr(body);

        builder_.SetInsertPoint(after);
    }

    // for i, x in list: x is the element itself, read or changed where it is, never copied
    void CodeGen::emit_list_loop(const ast::ForStmt &loop) {
        const Type &list = *type_of(*loop.iterable);
        if (list.kind == Type::Kind::Str) return emit_text_loop(loop);
        llvm::Type *element = types_.lower(*loop_types(loop).value);
        auto *i64 = llvm::Type::getInt64Ty(context_);

        begin_temporaries();
        llvm::Value *first = nullptr;
        llvm::Value *count = nullptr;
        if (list.kind == Type::Kind::Array) {
            const auto &array = static_cast<const sema::ArrayType &>(list);
            first = emit_address(*loop.iterable);
            count = llvm::ConstantInt::get(i64, array.length);
        } else if (const auto source = checker_.loop_source(loop, instance_)) {
            // for x in names: names.all() gives the values
            llvm::Value *slice = emit_items(*source, *loop.iterable);
            first = builder_.CreateExtractValue(slice, 0);
            count = builder_.CreateExtractValue(slice, 1);
        } else {
            llvm::Value *slice = emit_value(*loop.iterable);
            first = builder_.CreateExtractValue(slice, 0);
            count = builder_.CreateExtractValue(slice, 1);
        }
        keep_temporaries();

        llvm::AllocaInst *position = create_local(i64, loop.index ? loop.index->name : "position");
        builder_.CreateStore(llvm::ConstantInt::get(i64, 0), position);

        auto *check = llvm::BasicBlock::Create(context_, "for", current_->function);
        auto *body = llvm::BasicBlock::Create(context_, "for_body", current_->function);
        auto *next = llvm::BasicBlock::Create(context_, "for_next", current_->function);
        auto *after = llvm::BasicBlock::Create(context_, "after_for", current_->function);
        builder_.CreateBr(check);

        builder_.SetInsertPoint(check);
        llvm::Value *at = builder_.CreateLoad(i64, position);
        builder_.CreateCondBr(builder_.CreateICmpULT(at, count), body, after);

        builder_.SetInsertPoint(body);
        llvm::Value *address = builder_.CreateInBoundsGEP(element, first, at, loop.value.name);
        emit_loop_body(loop, next, after, address, position);

        builder_.SetInsertPoint(next);
        builder_.CreateStore(builder_.CreateAdd(builder_.CreateLoad(i64, position), llvm::ConstantInt::get(i64, 1)), position);
        builder_.CreateBr(check);

        builder_.SetInsertPoint(after);
    }

    // The loop's names live in a scope of their own around the body. A name is the place its value
    // is kept, so for &x in list writes straight into the list.
    // for r in text: a rune at a time, decoded by string::rune_at; i is the byte it starts at
    void CodeGen::emit_text_loop(const ast::ForStmt &loop) {
        auto *i64 = llvm::Type::getInt64Ty(context_);
        llvm::Function *rune_at = runtime_function("rune_at");
        if (!rune_at) return;

        begin_temporaries();
        llvm::Value *text = emit_value(*loop.iterable);
        keep_temporaries();
        llvm::Value *count = str_length(text);

        llvm::AllocaInst *position = create_local(i64, loop.index ? loop.index->name : "position");
        llvm::AllocaInst *following = create_local(i64, "following");
        llvm::AllocaInst *character = create_local(llvm::Type::getInt32Ty(context_), loop.value.name);
        builder_.CreateStore(llvm::ConstantInt::get(i64, 0), position);

        auto *check = llvm::BasicBlock::Create(context_, "for", current_->function);
        auto *body = llvm::BasicBlock::Create(context_, "for_body", current_->function);
        auto *next = llvm::BasicBlock::Create(context_, "for_next", current_->function);
        auto *after = llvm::BasicBlock::Create(context_, "after_for", current_->function);
        builder_.CreateBr(check);

        builder_.SetInsertPoint(check);
        llvm::Value *at = builder_.CreateLoad(i64, position);
        builder_.CreateCondBr(builder_.CreateICmpULT(at, count), body, after);

        builder_.SetInsertPoint(body);
        llvm::Value *decoded = builder_.CreateCall(rune_at, {text, at});
        builder_.CreateStore(builder_.CreateExtractValue(decoded, 0), character);
        builder_.CreateStore(builder_.CreateAdd(at, builder_.CreateExtractValue(decoded, 1)), following);
        emit_loop_body(loop, next, after, character, position);

        builder_.SetInsertPoint(next);
        builder_.CreateStore(builder_.CreateLoad(i64, following), position);
        builder_.CreateBr(check);

        builder_.SetInsertPoint(after);
    }

    // a top-level function of esl/string, which the compiler's own code calls
    llvm::Function *CodeGen::runtime_function(std::string_view name) {
        if (runtime_) {
            for (const auto &decl : runtime_->decls) {
                const auto *function = ast::as<ast::FunctionDecl>(decl.get());
                if (!function || function->name != name) continue;
                if (const auto found = functions_.find(function); found != functions_.end()) return found->second;
            }
        }
        diags_.report(Diagnostic::error("internal", std::format("string::{} is missing, and the compiler needs it", name))
                          .because("esl/string.elz didn't load, or is from another version of eliz"));
        return nullptr;
    }

    void CodeGen::emit_loop_body(const ast::ForStmt &loop, llvm::BasicBlock *next, llvm::BasicBlock *after, llvm::Value *value,
                                 llvm::Value *position) {
        const sema::LoopTypes types = loop_types(loop);
        current_->scopes.emplace_back();
        if (loop.index) declare_local(loop.index->name, position, types.position);
        if (loop.parts.empty()) {
            declare_local(loop.value.name, value, types.value);
        } else {
            // for (name, age) in people: each name is a part of the tuple in the list
            const auto &tuple = static_cast<const sema::TupleType &>(*types.value);
            for (std::size_t i = 0; i < loop.parts.size(); ++i)
                declare_local(loop.parts[i].name, builder_.CreateStructGEP(types_.lower(tuple), value, static_cast<unsigned>(i)),
                              tuple.elements[i]);
        }

        current_->loops.push_back(Loop{.continue_to = next, .break_to = after, .scope_depth = current_->scopes.size()});
        if (loop.body) emit_block(*loop.body);
        current_->loops.pop_back();
        if (block_is_open()) builder_.CreateBr(next);
        current_->scopes.pop_back();
    }

    void CodeGen::emit_return(const ast::ReturnStmt &stmt) {
        const bool returns_nothing = !current_->result || current_->result->kind == Type::Kind::Void;
        // the value is worked out before the defers run, so they can't change what's returned
        llvm::Value *value = nullptr;
        begin_temporaries();
        if (stmt.value && (returns_nothing || gives_nothing())) emit_value(*stmt.value); // funct shout() = println("HEY")
        else if (stmt.value) value = emit_value_as(*stmt.value, *current_->result);
        end_temporaries();
        if (gives_nothing()) value = succeeded(static_cast<const sema::UnionType &>(*current_->result));

        run_cleanups_down_to(0);
        if (!block_is_open()) return;
        if (value) builder_.CreateRet(value);
        else builder_.CreateRetVoid();
    }

    // ---- expressions ------------------------------------------------------------------------------

    llvm::Value *CodeGen::emit_value_as(const ast::Expr &expr, const Type &type) {
        return convert(emit_value(expr), *type_of(expr), type);
    }

    llvm::Value *CodeGen::emit_value(const ast::Expr &expr) {
        const Type &type = *type_of(expr);
        // generic types are checked as an error type for now
        if (type.kind == Type::Kind::Error) {
            if (current_ && !current_->reported_generics) report_unsupported("generic types", expr.location);
            if (current_) current_->reported_generics = true;
            return llvm::PoisonValue::get(types_.lower(type));
        }
        if (const auto store = checker_.store_of(expr, instance_)) return emit_stored(expr, type, *store);

        llvm::Value *value = emit_value_by_kind(expr, type);
        if (checker_.is_temporary(expr, instance_) && !current_->temporaries.empty()) {
            llvm::AllocaInst *address = create_local(value->getType(), "temporary");
            builder_.CreateStore(value, address);
            current_->temporaries.back().push_back(Temporary{.address = address, .type = &type});
        }
        return value;
    }

    // A variable, field or element stored somewhere else. Handed over, the old place is
    // emptied, so dropping it later frees nothing; otherwise the new place gets its own copy.
    llvm::Value *CodeGen::emit_stored(const ast::Expr &expr, const Type &type, sema::Store store) {
        // narrowed to a smaller union, which is laid out differently: the whole variable is moved or copied
        if (const auto place = narrowed_place(expr); place && place->narrowed->kind == Type::Kind::Union) {
            const sema::UnionType &whole = *place->whole;
            llvm::Value *value = nullptr;
            if (store == sema::Store::Copy) {
                value = builder_.CreateCall(copy_function(whole), {place->address});
            } else {
                value = builder_.CreateLoad(types_.lower(whole), place->address);
                builder_.CreateStore(llvm::Constant::getNullValue(value->getType()), place->address);
            }
            return convert_union(value, whole, static_cast<const sema::UnionType &>(*place->narrowed));
        }

        llvm::Value *address = emit_address(expr);
        if (store == sema::Store::Copy) return builder_.CreateCall(copy_function(type), {address});
        llvm::Type *lowered = types_.lower(type);
        llvm::Value *value = builder_.CreateLoad(lowered, address);
        builder_.CreateStore(llvm::Constant::getNullValue(lowered), address);
        return value;
    }

    llvm::Value *CodeGen::emit_value_by_kind(const ast::Expr &expr, const Type &type) {
        switch (expr.kind) {
            case ast::Expr::Kind::Integer:
            case ast::Expr::Kind::Float:
            case ast::Expr::Kind::String:
            case ast::Expr::Kind::Char:
            case ast::Expr::Kind::Bool:
            case ast::Expr::Kind::Null:
                return emit_literal(expr, type);
            case ast::Expr::Kind::Name:
                return emit_name(*ast::as<ast::NameExpr>(&expr));
            case ast::Expr::Kind::Switch:
                return emit_switch(*ast::as<ast::SwitchExpr>(&expr));
            case ast::Expr::Kind::Unary:
                return emit_unary(*ast::as<ast::UnaryExpr>(&expr));
            case ast::Expr::Kind::Binary:
                return emit_binary(*ast::as<ast::BinaryExpr>(&expr));
            case ast::Expr::Kind::Call:
                return emit_call(*ast::as<ast::CallExpr>(&expr));
            case ast::Expr::Kind::Member:
                return emit_member(*ast::as<ast::MemberExpr>(&expr));
            case ast::Expr::Kind::Index:
                return builder_.CreateLoad(types_.lower(type), emit_address(expr));
            case ast::Expr::Kind::Slice:
                return emit_slice(*ast::as<ast::SliceExpr>(&expr));
            case ast::Expr::Kind::If:
                return emit_if_expression(*ast::as<ast::IfExpr>(&expr));
            case ast::Expr::Kind::Tuple:
                return emit_tuple(*ast::as<ast::TupleExpr>(&expr));
            case ast::Expr::Kind::Construct:
                return emit_construct(*ast::as<ast::ConstructExpr>(&expr));
            case ast::Expr::Kind::InitList:
                return emit_init_list(*ast::as<ast::InitListExpr>(&expr));
            case ast::Expr::Kind::Sizeof: {
                const Type &measured = *written_type(*ast::as<ast::SizeofExpr>(&expr)->type);
                const std::uint64_t size = layout_.getTypeAllocSize(types_.lower(measured));
                return llvm::ConstantInt::get(types_.lower(type), size);
            }
            case ast::Expr::Kind::Lambda:
                return emit_lambda(*ast::as<ast::LambdaExpr>(&expr));
            case ast::Expr::Kind::Format:
                return emit_format(*ast::as<ast::FormatExpr>(&expr));
            case ast::Expr::Kind::Is:
                return emit_is(*ast::as<ast::IsExpr>(&expr));
            case ast::Expr::Kind::Else:
                return emit_else(*ast::as<ast::ElseExpr>(&expr));
            case ast::Expr::Kind::Try:
                return emit_try(*ast::as<ast::TryExpr>(&expr));
        }
        return llvm::UndefValue::get(types_.lower(type));
    }

    llvm::Value *CodeGen::emit_literal(const ast::Expr &expr, const Type &type) {
        llvm::Type *lowered = types_.lower(type);
        switch (expr.kind) {
            case ast::Expr::Kind::Integer: {
                // 1 can be a float too, where one is expected: var x @f64 = 1
                const std::uint64_t value = integer_value(ast::as<ast::IntegerExpr>(&expr)->text).value_or(0);
                if (type.kind == Type::Kind::Float) return llvm::ConstantFP::get(lowered, static_cast<double>(value));
                return llvm::ConstantInt::get(lowered, value);
            }
            case ast::Expr::Kind::Float: {
                std::string digits;
                for (const char c : ast::as<ast::FloatExpr>(&expr)->text)
                    if (c != '_') digits += c; // 1_000.5
                return llvm::ConstantFP::get(lowered, std::strtod(digits.c_str(), nullptr));
            }
            case ast::Expr::Kind::Char:
                return llvm::ConstantInt::get(lowered, char_value(ast::as<ast::CharExpr>(&expr)->text));
            case ast::Expr::Kind::String: {
                // stored with a \0 after it, so it also works as a C string
                const std::string bytes = string_value(ast::as<ast::StringExpr>(&expr)->text);
                llvm::Constant *stored = builder_.CreateGlobalString(bytes, "text", 0, module_.get());
                if (type.kind == Type::Kind::Pointer) return stored;
                return make_str(stored, llvm::ConstantInt::get(llvm::Type::getInt64Ty(context_), bytes.size()));
            }
            case ast::Expr::Kind::Bool:
                return llvm::ConstantInt::get(lowered, ast::as<ast::BoolExpr>(&expr)->value ? 1 : 0);
            case ast::Expr::Kind::Null:
                if (type.kind == Type::Kind::Null) return llvm::Constant::getNullValue(lowered); // the part of a ?T
                return llvm::ConstantPointerNull::get(llvm::PointerType::getUnqual(context_));
            default:
                return llvm::UndefValue::get(lowered);
        }
    }

    llvm::Value *CodeGen::emit_name(const ast::NameExpr &name) {
        if (const auto member = checker_.enum_value(name, instance_)) // Direction::North
            return llvm::ConstantInt::get(types_.lower(*type_of(name)), *member);
        if (const auto place = narrowed_place(name)) return load_narrowed(*place);
        if (name.path.size() == 1) {
            if (const Local *local = find_local(name.path[0])) return builder_.CreateLoad(types_.lower(*local->type), local->address);
        }

        if (llvm::Function *instance = instance_function(name)) // max!<i64> used as a value
            return function_value(instance, static_cast<const sema::FunctionType &>(*type_of(name)));

        const ast::Decl *decl = declaration_of(name);
        if (const auto *global = ast::as<ast::VarDecl>(decl)) {
            llvm::GlobalVariable *variable = globals_.at(global);
            return builder_.CreateLoad(variable->getValueType(), variable);
        }
        if (decl) {
            const auto function = functions_.find(decl);
            if (function != functions_.end()) // a function used as a value
                return function_value(function->second, static_cast<const sema::FunctionType &>(*type_of(name)));
        }
        report_unsupported("generic functions", name.location);
        return llvm::UndefValue::get(types_.lower(*type_of(name)));
    }

    llvm::Value *CodeGen::emit_address(const ast::Expr &expr) {
        switch (expr.kind) {
            case ast::Expr::Kind::Name: {
                const auto &name = *ast::as<ast::NameExpr>(&expr);
                // s narrowed to Circle is the Circle in s's payload; to a smaller union, it's a new value
                if (const auto place = narrowed_place(name)) {
                    if (place->narrowed->kind == Type::Kind::Union) break;
                    return payload_address(place->address, *place->whole);
                }
                if (name.path.size() == 1)
                    if (const Local *local = find_local(name.path[0])) return local->address;
                if (const auto *global = ast::as<ast::VarDecl>(declaration_of(name))) return globals_.at(global);
                break;
            }
            case ast::Expr::Kind::Member: {
                const auto &member = *ast::as<ast::MemberExpr>(&expr);
                if (const auto place = narrowed_place(member)) {
                    if (place->narrowed->kind == Type::Kind::Union) break;
                    return payload_address(place->address, *place->whole);
                }
                if (llvm::Value *address = field_address(member)) return address;
                break; // .len and .ptr are values, not places
            }
            case ast::Expr::Kind::Index: {
                const auto &index = *ast::as<ast::IndexExpr>(&expr);
                const Type &object = *type_of(*index.object);
                llvm::Value *position = to_index(emit_value(*index.index), *type_of(*index.index));
                llvm::Type *element = types_.lower(*type_of(expr));

                if (object.kind == Type::Kind::Array) {
                    llvm::Value *array = emit_address(*index.object);
                    llvm::Value *zero = llvm::ConstantInt::get(llvm::Type::getInt64Ty(context_), 0);
                    const auto length = static_cast<const sema::ArrayType &>(object).length;
                    check_in_range(position, llvm::ConstantInt::get(llvm::Type::getInt64Ty(context_), length), index.location);
                    return builder_.CreateInBoundsGEP(types_.lower(object), array, {zero, position});
                }
                // a pointer, or a slice or str's pointer to its first element; only a pointer has no end
                const auto source = checker_.index_source(index, instance_);
                llvm::Value *start = source ? emit_items(*source, *index.object) : emit_value(*index.object);
                if (source || object.kind == Type::Kind::Slice || object.kind == Type::Kind::Str) {
                    llvm::Value *length = object.kind == Type::Kind::Str ? str_length(start) : builder_.CreateExtractValue(start, 1);
                    check_in_range(position, length, index.location);
                    start = builder_.CreateExtractValue(start, 0);
                }
                return builder_.CreateInBoundsGEP(element, start, position);
            }
            case ast::Expr::Kind::Unary: {
                const auto &unary = *ast::as<ast::UnaryExpr>(&expr);
                if (unary.op == TokenKind::Star) return emit_value(*unary.operand); // *p is where p points
                break;
            }
            default:
                break;
        }

        // Not a place, such as a call's result: kept in a temporary, so a field or element can
        // still be taken from it
        llvm::Value *value = emit_value(expr);
        llvm::AllocaInst *temporary = create_local(value->getType(), "temporary");
        builder_.CreateStore(value, temporary);
        return temporary;
    }

    // xs[i] stops the program when i is past the end, saying where
    void CodeGen::check_in_range(llvm::Value *at, llvm::Value *length, SourceLocation where) {
        const auto *known_at = llvm::dyn_cast<llvm::ConstantInt>(at);
        const auto *known_length = llvm::dyn_cast<llvm::ConstantInt>(length);
        if (known_at && known_length && known_at->getZExtValue() < known_length->getZExtValue()) return;
        llvm::Function *out_of_range = runtime_function("out_of_range");
        if (!out_of_range) return;

        auto *bad = llvm::BasicBlock::Create(context_, "out_of_range", current_->function);
        auto *good = llvm::BasicBlock::Create(context_, "in_range", current_->function);
        builder_.CreateCondBr(builder_.CreateICmpULT(at, length), good, bad, llvm::MDBuilder(context_).createLikelyBranchWeights());

        builder_.SetInsertPoint(bad);
        const std::string place = std::format("{}:{}:{}", where.file, where.line, where.column);
        llvm::Constant *bytes = builder_.CreateGlobalString(place, "place", 0, module_.get());
        builder_.CreateCall(out_of_range, {at, length, make_str(bytes, llvm::ConstantInt::get(llvm::Type::getInt64Ty(context_), place.size()))});
        builder_.CreateUnreachable();
        builder_.SetInsertPoint(good);
    }

    // a[1..3]: where a's items start, moved on by 1, with 3 - 1 of them. The ends are checked:
    // from can't pass to, and to can't pass the end.
    llvm::Value *CodeGen::emit_slice(const ast::SliceExpr &slice) {
        const Type &object = *type_of(*slice.object);
        auto *i64 = llvm::Type::getInt64Ty(context_);
        llvm::Value *start = nullptr;
        llvm::Value *length = nullptr;
        if (object.kind == Type::Kind::Array) {
            start = emit_address(*slice.object);
            length = llvm::ConstantInt::get(i64, static_cast<const sema::ArrayType &>(object).length);
        } else {
            const auto source = checker_.slice_source(slice, instance_);
            llvm::Value *whole = source ? emit_items(*source, *slice.object) : emit_value(*slice.object);
            start = builder_.CreateExtractValue(whole, 0);
            length = object.kind == Type::Kind::Str ? str_length(whole) : builder_.CreateExtractValue(whole, 1);
        }
        llvm::Value *from = slice.from ? to_index(emit_value(*slice.from), *type_of(*slice.from)) : llvm::ConstantInt::get(i64, 0);
        llvm::Value *to = length;
        if (slice.to) {
            to = to_index(emit_value(*slice.to), *type_of(*slice.to));
            if (slice.inclusive) to = builder_.CreateAdd(to, llvm::ConstantInt::get(i64, 1));
        }
        check_range_in(from, to, length, slice.location);

        const Type &type = *type_of(slice);
        llvm::Type *element = type.kind == Type::Kind::Str ? builder_.getInt8Ty() : types_.lower(*static_cast<const sema::SliceType &>(type).element);
        llvm::Value *first = builder_.CreateInBoundsGEP(element, start, from);
        llvm::Value *count = builder_.CreateSub(to, from);
        if (type.kind == Type::Kind::Str) return make_str(first, count); // a view, so it doesn't own its bytes
        llvm::Value *value = builder_.CreateInsertValue(llvm::UndefValue::get(types_.lower(type)), first, {0});
        return builder_.CreateInsertValue(value, count, {1});
    }

    void CodeGen::check_range_in(llvm::Value *from, llvm::Value *to, llvm::Value *length, SourceLocation where) {
        llvm::Function *out_of_range = runtime_function("range_out_of_range");
        if (!out_of_range) return;
        auto *bad = llvm::BasicBlock::Create(context_, "out_of_range", current_->function);
        auto *good = llvm::BasicBlock::Create(context_, "in_range", current_->function);
        llvm::Value *fits = builder_.CreateAnd(builder_.CreateICmpULE(from, to), builder_.CreateICmpULE(to, length));
        builder_.CreateCondBr(fits, good, bad, llvm::MDBuilder(context_).createLikelyBranchWeights());

        builder_.SetInsertPoint(bad);
        const std::string place = std::format("{}:{}:{}", where.file, where.line, where.column);
        llvm::Constant *bytes = builder_.CreateGlobalString(place, "place", 0, module_.get());
        builder_.CreateCall(out_of_range, {from, to, length, make_str(bytes, llvm::ConstantInt::get(llvm::Type::getInt64Ty(context_), place.size()))});
        builder_.CreateUnreachable();
        builder_.SetInsertPoint(good);
    }

    llvm::Value *CodeGen::emit_unary(const ast::UnaryExpr &unary) {
        const Type &type = *type_of(unary);
        switch (unary.op) {
            case TokenKind::Minus: {
                llvm::Value *value = emit_value_as(*unary.operand, type);
                return type.kind == Type::Kind::Float ? builder_.CreateFNeg(value) : builder_.CreateNeg(value);
            }
            case TokenKind::Bang:
            case TokenKind::Tilde:
                return builder_.CreateNot(emit_value(*unary.operand));
            case TokenKind::Star:
                return builder_.CreateLoad(types_.lower(type), emit_value(*unary.operand));
            case TokenKind::Amp:
                return emit_address(*unary.operand);
            default:
                return llvm::UndefValue::get(types_.lower(type));
        }
    }

    llvm::Value *CodeGen::emit_binary(const ast::BinaryExpr &binary) {
        const TokenKind op = binary.op;
        if (op == TokenKind::AmpAmp || op == TokenKind::PipePipe) return emit_logical(binary);

        const Type &lhs_type = *type_of(*binary.lhs);
        const Type &rhs_type = *type_of(*binary.rhs);
        if ((lhs_type.kind == Type::Kind::Null && rhs_type.kind == Type::Kind::Union) ||
            (rhs_type.kind == Type::Kind::Null && lhs_type.kind == Type::Kind::Union))
            return emit_null_check(binary);
        if (llvm::Value *equal = emit_equality(binary, lhs_type, rhs_type)) return equal;

        // a shift keeps the type of what's shifted; the amount is made the same width for LLVM
        if (op == TokenKind::LtLt || op == TokenKind::GtGt) {
            llvm::Value *lhs = emit_value(*binary.lhs);
            llvm::Value *rhs = convert(emit_value(*binary.rhs), rhs_type, lhs_type);
            return emit_arithmetic(op, lhs, rhs, lhs_type);
        }

        if (op == TokenKind::Plus && lhs_type.kind == Type::Kind::Str && rhs_type.kind == Type::Kind::Str) {
            llvm::Value *lhs = emit_value(*binary.lhs);
            llvm::Value *rhs = emit_value(*binary.rhs);
            llvm::Function *finish = builder_method("finish");
            if (!finish) return llvm::PoisonValue::get(types_.lower(lhs_type));
            llvm::Type *builder_type = finish->getArg(0)->getType();
            llvm::AllocaInst *text_builder = create_local(builder_type, "joined");
            builder_.CreateStore(llvm::Constant::getNullValue(builder_type), text_builder);
            builder_.CreateCall(builder_method("add"), {text_builder, lhs});
            builder_.CreateCall(builder_method("add"), {text_builder, rhs});
            return builder_.CreateCall(finish, {builder_.CreateLoad(builder_type, text_builder)});
        }

        // both sides meet at one type first, as the checker worked out: i32 + i64 is done in i64
        const Type &common = &lhs_type == &rhs_type ? lhs_type : wider(lhs_type, rhs_type);
        llvm::Value *lhs = convert(emit_value(*binary.lhs), lhs_type, common);
        llvm::Value *rhs = convert(emit_value(*binary.rhs), rhs_type, common);

        const bool is_comparison = op == TokenKind::EqEq || op == TokenKind::BangEq || op == TokenKind::Lt ||
                                   op == TokenKind::LtEq || op == TokenKind::Gt || op == TokenKind::GtEq;
        if (is_comparison) return emit_comparison(op, lhs, rhs, common);
        check_divisor(op, rhs, common, binary.rhs->location);
        return emit_arithmetic(op, lhs, rhs, common);
    }

    // x / 0 stops the program, as it has no answer. Only whole numbers: a float divided by 0 is
    // infinity.
    void CodeGen::check_divisor(TokenKind op, llvm::Value *divisor, const Type &type, SourceLocation where) {
        if ((op != TokenKind::Slash && op != TokenKind::Percent) || type.kind != Type::Kind::Integer) return;
        if (const auto *known = llvm::dyn_cast<llvm::ConstantInt>(divisor); known && !known->isZero()) return;
        llvm::Function *divided_by_zero = runtime_function("divided_by_zero");
        if (!divided_by_zero) return;

        llvm::Value *zero = llvm::ConstantInt::get(divisor->getType(), 0);
        auto *bad = llvm::BasicBlock::Create(context_, "divided_by_zero", current_->function);
        auto *good = llvm::BasicBlock::Create(context_, "divisor_ok", current_->function);
        builder_.CreateCondBr(builder_.CreateICmpEQ(divisor, zero), bad, good, llvm::MDBuilder(context_).createUnlikelyBranchWeights());
        builder_.SetInsertPoint(bad);
        const std::string place = std::format("{}:{}:{}", where.file, where.line, where.column);
        llvm::Constant *bytes = builder_.CreateGlobalString(place, "place", 0, module_.get());
        builder_.CreateCall(divided_by_zero, {make_str(bytes, builder_.getInt64(place.size()))});
        builder_.CreateUnreachable();
        builder_.SetInsertPoint(good);
    }

    // a && b only looks at b when a is true, and a || b only when a is false
    llvm::Value *CodeGen::emit_logical(const ast::BinaryExpr &binary) {
        const bool is_and = binary.op == TokenKind::AmpAmp;
        llvm::Value *lhs = emit_value(*binary.lhs);
        llvm::BasicBlock *lhs_end = builder_.GetInsertBlock();

        auto *rhs_block = llvm::BasicBlock::Create(context_, is_and ? "and" : "or", current_->function);
        auto *after = llvm::BasicBlock::Create(context_, "after_logic", current_->function);
        if (is_and) builder_.CreateCondBr(lhs, rhs_block, after);
        else builder_.CreateCondBr(lhs, after, rhs_block);

        builder_.SetInsertPoint(rhs_block);
        begin_temporaries();
        llvm::Value *rhs = emit_value(*binary.rhs);
        end_temporaries();
        llvm::BasicBlock *rhs_end = builder_.GetInsertBlock();
        builder_.CreateBr(after);

        builder_.SetInsertPoint(after);
        llvm::PHINode *result = builder_.CreatePHI(llvm::Type::getInt1Ty(context_), 2);
        result->addIncoming(llvm::ConstantInt::get(llvm::Type::getInt1Ty(context_), is_and ? 0 : 1), lhs_end);
        result->addIncoming(rhs, rhs_end);
        return result;
    }

    llvm::Value *CodeGen::emit_arithmetic(TokenKind op, llvm::Value *lhs, llvm::Value *rhs, const Type &type) {
        if (type.kind == Type::Kind::Float) {
            switch (op) {
                case TokenKind::Plus: return builder_.CreateFAdd(lhs, rhs);
                case TokenKind::Minus: return builder_.CreateFSub(lhs, rhs);
                case TokenKind::Star: return builder_.CreateFMul(lhs, rhs);
                case TokenKind::Slash: return builder_.CreateFDiv(lhs, rhs);
                case TokenKind::Percent: return builder_.CreateFRem(lhs, rhs);
                default: break;
            }
        }
        // the same bits mean different numbers when signed: -1 or 255 for an 8-bit 0xFF
        const bool signed_numbers = is_signed(type);
        switch (op) {
            case TokenKind::Plus: return builder_.CreateAdd(lhs, rhs);
            case TokenKind::Minus: return builder_.CreateSub(lhs, rhs);
            case TokenKind::Star: return builder_.CreateMul(lhs, rhs);
            case TokenKind::Slash:
            case TokenKind::Percent: {
                const bool divides = op == TokenKind::Slash;
                if (!signed_numbers) return divides ? builder_.CreateUDiv(lhs, rhs) : builder_.CreateURem(lhs, rhs);
                // the smallest i32 / -1 doesn't fit in an i32; it wraps round to itself, as + and * do
                const auto *known = llvm::dyn_cast<llvm::ConstantInt>(rhs);
                if (known && !known->isMinusOne()) return divides ? builder_.CreateSDiv(lhs, rhs) : builder_.CreateSRem(lhs, rhs);
                llvm::Value *minus_one = builder_.CreateICmpEQ(rhs, llvm::ConstantInt::getSigned(rhs->getType(), -1));
                llvm::Value *safe = builder_.CreateSelect(minus_one, llvm::ConstantInt::get(rhs->getType(), 1), rhs);
                llvm::Value *result = divides ? builder_.CreateSDiv(lhs, safe) : builder_.CreateSRem(lhs, safe);
                llvm::Value *by_minus_one = divides ? builder_.CreateNeg(lhs) : llvm::ConstantInt::get(lhs->getType(), 0);
                return builder_.CreateSelect(minus_one, by_minus_one, result);
            }
            case TokenKind::Amp: return builder_.CreateAnd(lhs, rhs);
            case TokenKind::Pipe: return builder_.CreateOr(lhs, rhs);
            case TokenKind::Caret: return builder_.CreateXor(lhs, rhs);
            case TokenKind::LtLt: return builder_.CreateShl(lhs, rhs);
            case TokenKind::GtGt: return signed_numbers ? builder_.CreateAShr(lhs, rhs) : builder_.CreateLShr(lhs, rhs);
            default: return llvm::UndefValue::get(lhs->getType());
        }
    }

    llvm::Value *CodeGen::emit_comparison(TokenKind op, llvm::Value *lhs, llvm::Value *rhs, const Type &type) {
        if (type.kind == Type::Kind::Str && (op == TokenKind::EqEq || op == TokenKind::BangEq)) {
            llvm::Value *equal = builder_.CreateCall(str_equal(), {lhs, rhs});
            return op == TokenKind::EqEq ? equal : builder_.CreateNot(equal);
        }
        if (type.kind == Type::Kind::Str) {
            // string::compare gives below 0, 0 or above 0, which is then compared with 0
            llvm::Function *compare = runtime_function("compare");
            if (!compare) return builder_.getFalse();
            lhs = builder_.CreateCall(compare, {lhs, rhs});
            rhs = builder_.getInt32(0);
            switch (op) {
                case TokenKind::Lt: return builder_.CreateICmpSLT(lhs, rhs);
                case TokenKind::LtEq: return builder_.CreateICmpSLE(lhs, rhs);
                case TokenKind::Gt: return builder_.CreateICmpSGT(lhs, rhs);
                default: return builder_.CreateICmpSGE(lhs, rhs);
            }
        }
        if (type.kind == Type::Kind::Float) {
            switch (op) {
                case TokenKind::EqEq: return builder_.CreateFCmpOEQ(lhs, rhs);
                case TokenKind::BangEq: return builder_.CreateFCmpUNE(lhs, rhs); // nan != nan is true
                case TokenKind::Lt: return builder_.CreateFCmpOLT(lhs, rhs);
                case TokenKind::LtEq: return builder_.CreateFCmpOLE(lhs, rhs);
                case TokenKind::Gt: return builder_.CreateFCmpOGT(lhs, rhs);
                default: return builder_.CreateFCmpOGE(lhs, rhs);
            }
        }
        const bool signed_numbers = is_signed(type);
        switch (op) {
            case TokenKind::EqEq: return builder_.CreateICmpEQ(lhs, rhs);
            case TokenKind::BangEq: return builder_.CreateICmpNE(lhs, rhs);
            case TokenKind::Lt: return signed_numbers ? builder_.CreateICmpSLT(lhs, rhs) : builder_.CreateICmpULT(lhs, rhs);
            case TokenKind::LtEq: return signed_numbers ? builder_.CreateICmpSLE(lhs, rhs) : builder_.CreateICmpULE(lhs, rhs);
            case TokenKind::Gt: return signed_numbers ? builder_.CreateICmpSGT(lhs, rhs) : builder_.CreateICmpUGT(lhs, rhs);
            default: return signed_numbers ? builder_.CreateICmpSGE(lhs, rhs) : builder_.CreateICmpUGE(lhs, rhs);
        }
    }

    llvm::Value *CodeGen::emit_call(const ast::CallExpr &call) {
        // s.copy(): a new value with its own copy of everything s owns
        if (checker_.is_builtin_copy(call, instance_)) {
            const auto &member = *ast::as<ast::MemberExpr>(call.callee.get());
            const Type &object = *type_of(*member.object);
            const bool through_pointer = object.kind == Type::Kind::Pointer;
            const Type &owner = through_pointer ? *static_cast<const sema::PointerType &>(object).pointee : object;
            if (!checker_.needs_drop(&owner)) {
                llvm::Value *value = emit_value(*member.object);
                return through_pointer ? builder_.CreateLoad(types_.lower(owner), value) : value;
            }
            llvm::Value *address = through_pointer ? emit_value(*member.object) : emit_address(*member.object);
            return builder_.CreateCall(copy_function(owner), {address});
        }

        if (const auto *parts = checker_.union_call(call, instance_)) return emit_union_call(call, *parts);
        if (const auto index = checker_.interface_call(call, instance_)) return emit_interface_call(call, *index);

        // p.move(1, 2): the value before the dot is self
        if (const ast::FunctionDecl *method = method_called(call)) {
            const auto &member = *ast::as<ast::MemberExpr>(call.callee.get());
            const sema::Instance *instance = checker_.method_instance(call, instance_);
            const auto &type = instance ? *instance->type : static_cast<const sema::FunctionType &>(*type_of(*method));
            llvm::Function *callee = nullptr;
            if (instance) {
                callee = instance_functions_.at(instance);
            } else if (const auto function = functions_.find(method); function != functions_.end()) {
                callee = function->second;
            }
            if (!callee || !has_self(*method)) {
                report_unsupported("methods of generic types", member.member_location);
                return llvm::UndefValue::get(types_.lower(*type.result));
            }

            // &self gets the value's address, self a copy; through a pointer, the pointer is followed
            const Type &object = *type_of(*member.object);
            const bool through_pointer = object.kind == Type::Kind::Pointer;
            llvm::Value *self = nullptr;
            if (method->params.front().by_reference) {
                self = through_pointer ? emit_value(*member.object) : emit_address(*member.object);
            } else {
                self = emit_value(*member.object);
                if (through_pointer) self = builder_.CreateLoad(types_.lower(*type.params[0]), self);
            }

            std::vector<llvm::Value *> args{self};
            for (llvm::Value *arg : emit_arguments(call, type, 1)) args.push_back(arg);
            return builder_.CreateCall(callee, args);
        }

        const auto &type = static_cast<const sema::FunctionType &>(*type_of(*call.callee));

        // a function called by name is called directly; any other function value through its address
        if (const auto *name = ast::as<ast::NameExpr>(call.callee.get())) {
            if (llvm::Function *instance = instance_function(*name)) {
                return builder_.CreateCall(instance, emit_arguments(call, type, 0));
            }
            const ast::Decl *decl = declaration_of(*name);
            if (decl && decl->kind == ast::Decl::Kind::Function && !find_local(name->path[0])) {
                const auto function = functions_.find(decl);
                if (function == functions_.end()) {
                    report_unsupported("generic functions", name->location);
                    return llvm::UndefValue::get(types_.lower(*type.result));
                }
                const auto *declared = ast::as<ast::FunctionDecl>(decl);
                return builder_.CreateCall(function->second, emit_arguments(call, type, 0, !declared->body));
            }
        }
        // a function value: its code, given what's shared first
        llvm::Value *value = emit_value(*call.callee);
        std::vector<llvm::Value *> args{builder_.CreateExtractValue(value, 1)};
        for (llvm::Value *arg : emit_arguments(call, type, 0)) args.push_back(arg);
        return builder_.CreateCall(types_.lower_value_call(type), builder_.CreateExtractValue(value, 0), args);
    }

    std::vector<llvm::Value *> CodeGen::emit_arguments(const ast::CallExpr &call, const sema::FunctionType &function,
                                                       std::size_t first_param, bool for_c) {
        const std::size_t fixed = function.params.size() - first_param - (function.is_variadic ? 1 : 0);
        std::vector<llvm::Value *> values;
        for (std::size_t i = 0; i < call.args.size() && i < fixed; ++i) {
            const Type &param = *function.params[first_param + i];
            if (for_c && param.kind == Type::Kind::Function) values.push_back(c_callback(*call.args[i]));
            else values.push_back(emit_argument(*call.args[i], param));
        }

        // sum(1, 2, 3) with nums ...@i32: the extras go in an array, and nums is a slice of it
        if (function.is_variadic) {
            const auto &slice = static_cast<const sema::SliceType &>(*function.params.back());
            std::vector<llvm::Value *> extras;
            for (std::size_t i = fixed; i < call.args.size(); ++i) {
                extras.push_back(emit_argument(*call.args[i], *slice.element));
            }
            values.push_back(make_slice(*slice.element, extras));
        }

        // C's ... takes small numbers as an int and floats as a double, so they're widened to that
        if (function.is_c_variadic) {
            for (std::size_t i = fixed; i < call.args.size(); ++i) {
                const Type &type = *type_of(*call.args[i]);
                llvm::Value *value = emit_value(*call.args[i]);
                if (type.kind == Type::Kind::Float && bits_of(type) < 64)
                    value = builder_.CreateFPExt(value, llvm::Type::getDoubleTy(context_));
                else if (type.kind == Type::Kind::Bool)
                    value = builder_.CreateZExt(value, llvm::Type::getInt32Ty(context_));
                else if (is_integer_like(type) && bits_of(type) < 32)
                    value = builder_.CreateIntCast(value, llvm::Type::getInt32Ty(context_), is_signed(type));
                values.push_back(value);
            }
        }
        return values;
    }

    // names.all(), for a loop over names or names[i]
    llvm::Value *CodeGen::emit_items(const sema::LoopSource &source, const ast::Expr &object) {
        llvm::Function *all = source.instance ? instance_functions_.at(source.instance) : functions_.at(source.method);
        const bool by_reference = source.method->params.front().by_reference;
        llvm::Value *self = by_reference ? emit_address(object) : emit_value(object);
        return builder_.CreateCall(all, {self});
    }

    // p.x as declared, narrowed or not; null for .len and .ptr, which are values
    llvm::Value *CodeGen::field_address(const ast::MemberExpr &member) {
        const Type &object = *type_of(*member.object);
        // p.x through a pointer is the field of what p points to
        const bool through_pointer = object.kind == Type::Kind::Pointer;
        const Type &owner = through_pointer ? *static_cast<const sema::PointerType &>(object).pointee : object;
        if (owner.kind == Type::Kind::Tuple) {
            llvm::Value *base = through_pointer ? emit_value(*member.object) : emit_address(*member.object);
            const auto position = static_cast<unsigned>(*ast::tuple_position(member));
            return builder_.CreateStructGEP(types_.lower(owner), base, position);
        }
        if (owner.kind != Type::Kind::Struct) return nullptr;

        llvm::Value *base = through_pointer ? emit_value(*member.object) : emit_address(*member.object);
        const auto &structure = static_cast<const sema::StructType &>(owner);
        const auto index = static_cast<unsigned>(field_index(structure, member.member));
        return builder_.CreateStructGEP(types_.lower(owner), base, index, member.member);
    }

    llvm::Value *CodeGen::load_narrowed(const NarrowedPlace &place) {
        const sema::UnionType &whole = *place.whole;
        if (place.narrowed->kind == Type::Kind::Union) return narrow_union(builder_.CreateLoad(types_.lower(whole), place.address), whole, *place.narrowed);
        return builder_.CreateLoad(types_.lower(*place.narrowed), payload_address(place.address, whole));
    }

    llvm::Value *CodeGen::emit_member(const ast::MemberExpr &member) {
        if (const auto place = narrowed_place(member)) return load_narrowed(*place);
        const Type &object = *type_of(*member.object);
        const bool through_pointer = object.kind == Type::Kind::Pointer;
        const Type &owner = through_pointer ? *static_cast<const sema::PointerType &>(object).pointee : object;

        if (owner.kind == Type::Kind::Struct || owner.kind == Type::Kind::Tuple)
            return builder_.CreateLoad(types_.lower(*type_of(member)), emit_address(member));

        // an array's length is part of its type; a str or slice keeps its pointer and length
        if (owner.kind == Type::Kind::Array)
            return llvm::ConstantInt::get(llvm::Type::getInt64Ty(context_), static_cast<const sema::ArrayType &>(owner).length);
        llvm::Value *value = emit_value(*member.object);
        if (through_pointer) value = builder_.CreateLoad(types_.lower(owner), value);
        if (member.member == "len" && owner.kind == Type::Kind::Str) return str_length(value);
        return builder_.CreateExtractValue(value, member.member == "len" ? 1 : 0);
    }

    llvm::Value *CodeGen::emit_if_expression(const ast::IfExpr &if_expr) {
        const Type &type = *type_of(if_expr);
        llvm::Value *condition = emit_value(*if_expr.condition);
        auto *then_block = llvm::BasicBlock::Create(context_, "then", current_->function);
        auto *else_block = llvm::BasicBlock::Create(context_, "else", current_->function);
        auto *after = llvm::BasicBlock::Create(context_, "after_if", current_->function);
        builder_.CreateCondBr(condition, then_block, else_block);

        builder_.SetInsertPoint(then_block);
        begin_temporaries();
        llvm::Value *then_value = emit_value_as(*if_expr.then_value, type);
        end_temporaries();
        llvm::BasicBlock *then_end = builder_.GetInsertBlock();
        builder_.CreateBr(after);

        builder_.SetInsertPoint(else_block);
        begin_temporaries();
        llvm::Value *else_value = emit_value_as(*if_expr.else_value, type);
        end_temporaries();
        llvm::BasicBlock *else_end = builder_.GetInsertBlock();
        builder_.CreateBr(after);

        builder_.SetInsertPoint(after);
        llvm::PHINode *result = builder_.CreatePHI(types_.lower(type), 2);
        result->addIncoming(then_value, then_end);
        result->addIncoming(else_value, else_end);
        return result;
    }

    llvm::Value *CodeGen::emit_tuple(const ast::TupleExpr &tuple) {
        const auto &type = static_cast<const sema::TupleType &>(*type_of(tuple));
        llvm::Value *value = llvm::UndefValue::get(types_.lower(type));
        for (std::size_t i = 0; i < tuple.elements.size(); ++i)
            value = builder_.CreateInsertValue(value, emit_value_as(*tuple.elements[i], *type.elements[i]), {static_cast<unsigned>(i)});
        return value;
    }

    // s.area() on a Circle | Rect: the arguments once, then the area of whichever part s holds
    llvm::Value *CodeGen::emit_union_call(const ast::CallExpr &call, const std::vector<sema::PartMethod> &parts) {
        const auto &member = *ast::as<ast::MemberExpr>(call.callee.get());
        const Type &object = *type_of(*member.object);
        const bool through_pointer = object.kind == Type::Kind::Pointer;
        const auto &whole = static_cast<const sema::UnionType &>(through_pointer ? *static_cast<const sema::PointerType &>(object).pointee
                                                                                 : object);
        llvm::Value *address = through_pointer ? emit_value(*member.object) : emit_address(*member.object);
        const std::vector<llvm::Value *> args = emit_arguments(call, *parts.front().type, 1);
        const Type &result_type = *parts.front().type->result;
        const bool gives_value = result_type.kind != Type::Kind::Void;
        llvm::AllocaInst *result = gives_value ? create_local(types_.lower(result_type), "result") : nullptr;

        llvm::Value *tag = builder_.CreateLoad(builder_.getInt32Ty(), builder_.CreateStructGEP(types_.lower(whole), address, 0));
        auto *after = llvm::BasicBlock::Create(context_, "after_call", current_->function);
        llvm::SwitchInst *pick = builder_.CreateSwitch(tag, after);
        for (std::size_t i = 0; i < parts.size(); ++i) {
            auto *block = llvm::BasicBlock::Create(context_, "call_part", current_->function);
            pick->addCase(builder_.getInt32(static_cast<std::uint32_t>(i)), block);
            builder_.SetInsertPoint(block);
            const sema::PartMethod &part = parts[i];
            llvm::Value *payload = payload_address(address, whole);
            llvm::Value *self = part.method->params.front().by_reference ? payload
                                                                          : builder_.CreateLoad(types_.lower(*whole.parts[i]), payload);
            std::vector<llvm::Value *> part_args{self};
            part_args.insert(part_args.end(), args.begin(), args.end());
            llvm::Function *callee = part.instance ? instance_functions_.at(part.instance) : functions_.at(part.method);
            llvm::Value *value = builder_.CreateCall(callee, part_args);
            if (result) builder_.CreateStore(value, result);
            builder_.CreateBr(after);
        }
        builder_.SetInsertPoint(after);
        return result ? builder_.CreateLoad(result->getAllocatedType(), result) : nullptr;
    }

    llvm::Value *CodeGen::emit_construct(const ast::ConstructExpr &construct) {
        const Type &type = *written_type(*construct.type);

        if (type.kind == Type::Kind::Str) {
            if (construct.args.size() == 2) {
                llvm::Value *bytes = emit_value(*construct.args[0]);
                llvm::Value *count = to_index(emit_value(*construct.args[1]), *type_of(*construct.args[1]));
                return make_str(bytes, count);
            }
            const Type &from = *type_of(*construct.args[0]);
            llvm::Value *value = emit_value(*construct.args[0]);
            return from.kind == Type::Kind::Str ? value : c_string_to_str(value);
        }

        if (type.kind == Type::Kind::Slice) {
            llvm::Value *items = emit_value(*construct.args[0]);
            llvm::Value *count = to_index(emit_value(*construct.args[1]), *type_of(*construct.args[1]));
            llvm::Value *slice = llvm::UndefValue::get(types_.lower(type));
            slice = builder_.CreateInsertValue(slice, items, {0});
            return builder_.CreateInsertValue(slice, count, {1});
        }

        if (type.kind == Type::Kind::Struct) {
            const auto &structure = static_cast<const sema::StructType &>(type);
            llvm::Value *value = llvm::UndefValue::get(types_.lower(type));
            for (std::size_t i = 0; i < structure.fields.size(); ++i)
                value = builder_.CreateInsertValue(value, emit_value_as(*construct.args[i], *structure.fields[i].type),
                                                   {static_cast<unsigned>(i)});
            return value;
        }

        // @i64(x), @f32(x), @*u8(p): one value, converted
        return emit_value_as(*construct.args[0], type);
    }

    llvm::Value *CodeGen::emit_init_list(const ast::InitListExpr &list) {
        const Type &type = *type_of(list);

        if (type.kind == Type::Kind::Struct) {
            const auto &structure = static_cast<const sema::StructType &>(type);
            llvm::Value *value = llvm::Constant::getNullValue(types_.lower(type));
            std::vector<bool> given(structure.fields.size(), false);
            for (std::size_t i = 0; i < list.elements.size(); ++i) {
                const auto &element = list.elements[i];
                const std::string_view field_name = sema::Checker::element_field(list, i, structure);
                const std::size_t index = field_name.empty() ? i : field_index(structure, field_name);
                llvm::Value *field = emit_value_as(*element.value, *structure.fields[index].type);
                value = builder_.CreateInsertValue(value, field, {static_cast<unsigned>(index)});
                given[index] = true;
            }
            // the rest have defaults, made anew each time; they were checked outside any generic code
            for (std::size_t index = 0; index < structure.fields.size(); ++index) {
                const auto &default_value = structure.decl.fields[index].default_value;
                if (given[index] || !default_value) continue;
                const sema::Instance *outer = std::exchange(instance_, nullptr);
                llvm::Value *field = emit_value_as(*default_value, *structure.fields[index].type);
                instance_ = outer;
                value = builder_.CreateInsertValue(value, field, {static_cast<unsigned>(index)});
            }
            return value;
        }

        const bool is_array = type.kind == Type::Kind::Array;
        const Type &element_type = is_array ? *static_cast<const sema::ArrayType &>(type).element
                                            : *static_cast<const sema::SliceType &>(type).element;
        std::vector<llvm::Value *> values;
        for (const auto &element : list.elements) values.push_back(emit_value_as(*element.value, element_type));
        if (!is_array) return make_slice(element_type, values);

        llvm::Value *value = llvm::UndefValue::get(types_.lower(type));
        for (std::size_t i = 0; i < values.size(); ++i) value = builder_.CreateInsertValue(value, values[i], {static_cast<unsigned>(i)});
        return value;
    }

    // A lambda is a function of its own, made where it's written; its value is that function's address
    // A lambda's code, then its value: the code, and what it took from around it. One that took
    // nothing is a plain function, which C can call too.
    llvm::Value *CodeGen::emit_lambda(const ast::LambdaExpr &lambda) {
        const auto &type = static_cast<const sema::FunctionType &>(*type_of(lambda));
        const std::vector<sema::Capture> captures = checker_.captures(lambda, instance_);
        llvm::Function *code = emit_lambda_code(lambda);
        auto *pointer = llvm::PointerType::getUnqual(context_);
        if (captures.empty()) return function_value(code, type);

        // what it takes: { users, drop, the copies and shared addresses }
        std::vector<llvm::Type *> fields{llvm::Type::getInt64Ty(context_), pointer};
        for (const auto &capture : captures) fields.push_back(capture.shared ? pointer : types_.lower(*capture.type));
        auto *taken_type = llvm::StructType::get(context_, fields);
        const std::uint64_t size = layout_.getTypeAllocSize(taken_type);
        llvm::Value *taken = builder_.CreateCall(c_function("malloc", pointer, {llvm::Type::getInt64Ty(context_)}), {builder_.getInt64(size)});
        builder_.CreateStore(builder_.getInt64(1), builder_.CreateStructGEP(taken_type, taken, 0));
        builder_.CreateStore(lambda_drop(lambda, taken_type, captures), builder_.CreateStructGEP(taken_type, taken, 1));
        for (std::size_t i = 0; i < captures.size(); ++i) {
            const auto &capture = captures[i];
            const Local *local = find_local(capture.name);
            llvm::Value *place = builder_.CreateStructGEP(taken_type, taken, static_cast<unsigned>(i + 2));
            if (!local) continue;
            if (capture.shared) {
                builder_.CreateStore(local->address, place);
            } else if (checker_.needs_drop(capture.type)) {
                builder_.CreateStore(builder_.CreateCall(copy_function(*capture.type), {local->address}), place);
            } else {
                builder_.CreateStore(builder_.CreateLoad(types_.lower(*capture.type), local->address), place);
            }
        }
        llvm::Value *value = llvm::UndefValue::get(types_.lower(type));
        value = builder_.CreateInsertValue(value, code, 0);
        return builder_.CreateInsertValue(value, taken, 1);
    }

    llvm::Function *CodeGen::emit_lambda_code(const ast::LambdaExpr &lambda) {
        const auto key = std::make_pair(&lambda, instance_);
        if (const auto known = lambda_code_.find(key); known != lambda_code_.end()) return known->second;
        const auto &type = static_cast<const sema::FunctionType &>(*type_of(lambda));
        const std::vector<sema::Capture> captures = checker_.captures(lambda, instance_);
        const bool takes = !captures.empty();
        auto *function = llvm::Function::Create(takes ? types_.lower_value_call(type) : types_.lower_function(type),
                                                llvm::Function::InternalLinkage, std::format("lambda.{}", lambda_count_++), module_.get());
        lambda_code_[key] = function;

        FunctionState *outer = current_;
        const llvm::IRBuilderBase::InsertPointGuard come_back(builder_);
        FunctionState state;
        begin_function(state, function, type.result);
        const unsigned first = takes ? 1 : 0;
        if (takes) {
            // each name it took is read from what it was given
            auto *pointer = llvm::PointerType::getUnqual(context_);
            std::vector<llvm::Type *> fields{llvm::Type::getInt64Ty(context_), pointer};
            for (const auto &capture : captures) fields.push_back(capture.shared ? pointer : types_.lower(*capture.type));
            auto *taken_type = llvm::StructType::get(context_, fields);
            llvm::Value *taken = function->getArg(0);
            for (std::size_t i = 0; i < captures.size(); ++i) {
                llvm::Value *place = builder_.CreateStructGEP(taken_type, taken, static_cast<unsigned>(i + 2), captures[i].name);
                if (captures[i].shared) place = builder_.CreateLoad(pointer, place);
                declare_local(captures[i].name, place, captures[i].type);
            }
        }
        for (std::size_t i = 0; i < lambda.params.size(); ++i) {
            llvm::Argument *argument = function->getArg(static_cast<unsigned>(i) + first);
            llvm::AllocaInst *address = create_local(argument->getType(), lambda.params[i].name);
            builder_.CreateStore(argument, address);
            declare_local(lambda.params[i].name, address, type.params[i]);
        }
        if (lambda.body) emit_statement(*lambda.body);
        finish_function();
        current_ = outer;
        return function;
    }

    // frees what a lambda took, when the last copy of it is dropped
    llvm::Function *CodeGen::lambda_drop(const ast::LambdaExpr &lambda, llvm::StructType *taken_type,
                                         const std::vector<sema::Capture> &captures) {
        auto *pointer = llvm::PointerType::getUnqual(context_);
        auto *function = llvm::Function::Create(llvm::FunctionType::get(llvm::Type::getVoidTy(context_), {pointer}, false),
                                                llvm::Function::InternalLinkage, "lambda.drop", module_.get());
        llvm::IRBuilder<> build(llvm::BasicBlock::Create(context_, "entry", function));
        for (std::size_t i = 0; i < captures.size(); ++i) {
            if (captures[i].shared || !checker_.needs_drop(captures[i].type)) continue;
            build.CreateCall(drop_function(*captures[i].type), {build.CreateStructGEP(taken_type, function->getArg(0), static_cast<unsigned>(i + 2))});
        }
        build.CreateCall(c_function("free", llvm::Type::getVoidTy(context_), {pointer}), {function->getArg(0)});
        build.CreateRetVoid();
        (void)lambda;
        return function;
    }

    // A plain function as a value: its code is a small function that ignores what's shared
    llvm::Value *CodeGen::function_value(llvm::Function *plain, const sema::FunctionType &type) {
        llvm::Function *&wrapper = value_wrappers_[plain];
        if (!wrapper) {
            wrapper = llvm::Function::Create(types_.lower_value_call(type), llvm::Function::InternalLinkage,
                                             plain->getName() + ".value", module_.get());
            llvm::IRBuilder<> build(llvm::BasicBlock::Create(context_, "entry", wrapper));
            std::vector<llvm::Value *> args;
            for (unsigned i = 1; i < wrapper->arg_size(); ++i) args.push_back(wrapper->getArg(i));
            llvm::Value *result = build.CreateCall(plain, args);
            if (result->getType()->isVoidTy()) build.CreateRetVoid();
            else build.CreateRet(result);
        }
        auto *value_type = llvm::cast<llvm::StructType>(types_.lower(type));
        return llvm::ConstantStruct::get(value_type, {wrapper, llvm::ConstantPointerNull::get(llvm::PointerType::getUnqual(context_))});
    }

    // what a C function is given for a callback: a plain function, not a value with something shared
    llvm::Value *CodeGen::c_callback(const ast::Expr &expr) {
        if (const auto *name = ast::as<ast::NameExpr>(&expr)) {
            if (llvm::Function *instance = instance_function(*name)) return instance;
            if (const ast::Decl *decl = declaration_of(*name); decl && decl->kind == ast::Decl::Kind::Function && !find_local(name->path[0]))
                if (const auto found = functions_.find(decl); found != functions_.end()) return found->second;
        }
        if (const auto *lambda = ast::as<ast::LambdaExpr>(&expr); lambda && checker_.captures(*lambda, instance_).empty())
            return emit_lambda_code(*lambda);
        diags_.report(Diagnostic::error("c-callback", "a C function can only be given a function by its name, or a lambda that "
                                                      "takes nothing from around it")
                          .primary(expr.span)
                          .because("C calls it as a plain function, with nowhere to keep what a lambda took"));
        return llvm::ConstantPointerNull::get(llvm::PointerType::getUnqual(context_));
    }

    // f"x is {x}": a string::Builder, given each part in turn
    llvm::Value *CodeGen::emit_format(const ast::FormatExpr &format) {
        const bool has_value = std::ranges::any_of(format.parts, [](const auto &part) { return part.value != nullptr; });
        if (!has_value) {
            std::string text; // f"just text" is a plain string, which costs nothing
            for (const auto &part : format.parts) text += part.text;
            llvm::Constant *stored = builder_.CreateGlobalString(text, "text", 0, module_.get());
            return make_str(stored, llvm::ConstantInt::get(llvm::Type::getInt64Ty(context_), text.size()));
        }

        llvm::Function *finish = builder_method("finish");
        if (!finish) return llvm::PoisonValue::get(types_.lower(*type_of(format)));
        llvm::Type *builder_type = finish->getArg(0)->getType();
        llvm::AllocaInst *text_builder = create_local(builder_type, "text_builder");
        builder_.CreateStore(llvm::Constant::getNullValue(builder_type), text_builder); // empty, as Builder::new() makes it

        for (const auto &part : format.parts) {
            if (part.value) {
                emit_format_value(text_builder, part, *type_of(format));
                continue;
            }
            llvm::Constant *stored = builder_.CreateGlobalString(part.text, "text", 0, module_.get());
            llvm::Value *text = make_str(stored, llvm::ConstantInt::get(llvm::Type::getInt64Ty(context_), part.text.size()));
            builder_.CreateCall(builder_method("add"), {text_builder, text});
        }
        return builder_.CreateCall(finish, {builder_.CreateLoad(builder_type, text_builder)});
    }

    void CodeGen::emit_format_value(llvm::Value *text_builder, const ast::FormatExpr::Part &part, const Type &text) {
        const Type &type = *type_of(*part.value);
        if (!part.width) {
            emit_format_text(text_builder, emit_value(*part.value), type, part.decimals);
            return;
        }
        // {x:8}: the text made on its own first, so it can be measured and padded
        llvm::Function *finish = builder_method("finish");
        llvm::Function *add_padded = builder_method("add_padded");
        if (!finish || !add_padded) return;
        llvm::Type *builder_type = finish->getArg(0)->getType();
        llvm::AllocaInst *piece_builder = create_local(builder_type, "piece_builder");
        builder_.CreateStore(llvm::Constant::getNullValue(builder_type), piece_builder);
        emit_format_text(piece_builder, emit_value(*part.value), type, part.decimals);
        llvm::Value *piece = builder_.CreateCall(finish, {builder_.CreateLoad(builder_type, piece_builder)});

        // numbers line up on the right, anything else on the left, unless it says
        const bool number = std::ranges::all_of(sema::parts_of(&type), [](const Type *p) {
            return p->kind == Type::Kind::Integer || p->kind == Type::Kind::Float;
        });
        const char align = part.align ? part.align : number ? '>' : '<';
        builder_.CreateCall(add_padded, {text_builder, piece, builder_.getInt64(*part.width), builder_.getInt8(static_cast<std::uint8_t>(align)),
                                         builder_.getInt1(part.zeros)});
        llvm::AllocaInst *held = create_local(piece->getType(), "piece");
        builder_.CreateStore(piece, held);
        drop(held, text);
    }

    // Inside a list, tuple or struct, text is shown in quotes, so {"a, b"} isn't taken for two
    void CodeGen::emit_format_text(llvm::Value *text_builder, llvm::Value *value, const Type &type, std::optional<std::uint32_t> decimals,
                                   bool inside) {
        auto *i64 = llvm::Type::getInt64Ty(context_);
        auto *f64 = llvm::Type::getDoubleTy(context_);
        const auto add_text = [&](std::string_view text) {
            llvm::Value *stored = builder_.CreateGlobalString(text, "text", 0, module_.get());
            builder_.CreateCall(builder_method("add"), {text_builder, make_str(stored, builder_.getInt64(text.size()))});
        };

        switch (type.kind) {
            case Type::Kind::Str:
                if (inside) add_text("\"");
                builder_.CreateCall(builder_method("add"), {text_builder, value});
                if (inside) add_text("\"");
                return;
            case Type::Kind::Bool:
                builder_.CreateCall(builder_method("add_bool"), {text_builder, value});
                return;
            case Type::Kind::Rune:
                if (inside) add_text("'");
                builder_.CreateCall(builder_method("add_rune"), {text_builder, value});
                if (inside) add_text("'");
                return;
            case Type::Kind::Slice:
            case Type::Kind::Array:
            case Type::Kind::Tuple:
            case Type::Kind::Struct:
            case Type::Kind::Interface:
                builder_.CreateCall(format_function(type), {text_builder, value});
                return;
            case Type::Kind::Enum: // its member's name
                builder_.CreateCall(builder_method("add"), {text_builder, builder_.CreateCall(enum_names(type), {value})});
                return;
            case Type::Kind::Integer: {
                const bool signed_number = is_signed(type);
                llvm::Value *wide = builder_.CreateIntCast(value, i64, signed_number);
                builder_.CreateCall(builder_method(signed_number ? "add_int" : "add_uint"), {text_builder, wide});
                return;
            }
            case Type::Kind::Float: {
                llvm::Value *wide = builder_.CreateFPExt(value, f64);
                if (decimals) {
                    llvm::Value *count = llvm::ConstantInt::get(llvm::Type::getInt32Ty(context_), *decimals);
                    builder_.CreateCall(builder_method("add_float"), {text_builder, wide, count});
                } else {
                    builder_.CreateCall(builder_method("add_float_trimmed"), {text_builder, wide});
                }
                return;
            }
            case Type::Kind::Null: {
                llvm::Value *text = make_str(builder_.CreateGlobalString("null", "text", 0, module_.get()), builder_.getInt64(4));
                builder_.CreateCall(builder_method("add"), {text_builder, text});
                return;
            }
            case Type::Kind::Union: {
                // whichever part it holds
                const auto &whole = static_cast<const sema::UnionType &>(type);
                llvm::Function *function = builder_.GetInsertBlock()->getParent();
                auto *after = llvm::BasicBlock::Create(context_, "after_part", function);
                llvm::SwitchInst *pick = builder_.CreateSwitch(builder_.CreateExtractValue(value, 0), after);
                for (std::size_t i = 0; i < whole.parts.size(); ++i) {
                    auto *block = llvm::BasicBlock::Create(context_, "format_part", function);
                    pick->addCase(builder_.getInt32(static_cast<std::uint32_t>(i)), block);
                    builder_.SetInsertPoint(block);
                    emit_format_text(text_builder, narrow_union(value, whole, *whole.parts[i]), *whole.parts[i], decimals, inside);
                    builder_.CreateBr(after);
                }
                builder_.SetInsertPoint(after);
                return;
            }
            default:
                return; // the checker allows nothing else
        }
    }

    // How a list, tuple or struct looks: {1, 2}, (1, "a"), Point { x: 1, y: 2 }, or what its
    // to_text says. One function for each type, which adds it to a string::Builder.
    llvm::Function *CodeGen::format_function(const Type &type) {
        if (const auto known = format_functions_.find(&type); known != format_functions_.end()) return known->second;

        auto *pointer = llvm::PointerType::getUnqual(context_);
        auto *i64 = llvm::Type::getInt64Ty(context_);
        llvm::Type *lowered = types_.lower(type);
        auto *function = llvm::Function::Create(llvm::FunctionType::get(llvm::Type::getVoidTy(context_), {pointer, lowered}, false),
                                                llvm::Function::InternalLinkage, "eliz.format." + sema::to_string(type), module_.get());
        format_functions_[&type] = function;

        const llvm::IRBuilderBase::InsertPointGuard come_back(builder_);
        builder_.SetInsertPoint(llvm::BasicBlock::Create(context_, "entry", function));
        llvm::Value *text_builder = function->getArg(0);
        llvm::Value *value = function->getArg(1);
        const auto add_text = [&](std::string_view text) {
            llvm::Value *stored = builder_.CreateGlobalString(text, "text", 0, module_.get());
            builder_.CreateCall(builder_method("add"), {text_builder, make_str(stored, builder_.getInt64(text.size()))});
        };

        // a Shape with funct to_text(self) @str: whatever it holds says how it looks
        if (type.kind == Type::Kind::Interface) {
            const auto &interface = static_cast<const sema::InterfaceType &>(type);
            const auto methods = sema::Checker::interface_methods(interface.decl);
            const auto to_text = std::ranges::find_if(methods, [](const ast::FunctionDecl *m) { return m->name == "to_text"; });
            const auto &shape = static_cast<const sema::FunctionType &>(*type_of(**to_text));
            llvm::Value *table = builder_.CreateExtractValue(value, 1);
            const auto index = static_cast<std::uint64_t>(2 + (to_text - methods.begin())); // after drop and copy
            llvm::Value *call = builder_.CreateLoad(pointer, builder_.CreateConstInBoundsGEP1_64(pointer, table, index));
            llvm::Value *shown = builder_.CreateCall(interface_method_type(shape), call, {builder_.CreateExtractValue(value, 0)});
            builder_.CreateCall(builder_method("add"), {text_builder, shown});
            llvm::AllocaInst *held = builder_.CreateAlloca(shown->getType());
            builder_.CreateStore(shown, held);
            drop(held, *shape.result);
            builder_.CreateRetVoid();
            return function;
        }

        if (const auto text = type.kind == Type::Kind::Struct ? checker_.text_method(&type) : std::nullopt) {
            llvm::Function *to_text = text->instance ? instance_functions_.at(text->instance) : functions_.at(text->method);
            llvm::Value *shown = builder_.CreateCall(to_text, {value});
            builder_.CreateCall(builder_method("add"), {text_builder, shown});
            llvm::AllocaInst *held = builder_.CreateAlloca(shown->getType());
            builder_.CreateStore(shown, held);
            const Type &result = *(text->instance ? text->instance->type->result
                                                  : static_cast<const sema::FunctionType &>(*type_of(*text->method)).result);
            drop(held, result);
            builder_.CreateRetVoid();
            return function;
        }

        switch (type.kind) {
            case Type::Kind::Slice:
            case Type::Kind::Array: {
                const bool is_slice = type.kind == Type::Kind::Slice;
                const Type &element = is_slice ? *static_cast<const sema::SliceType &>(type).element
                                               : *static_cast<const sema::ArrayType &>(type).element;
                llvm::Value *first = nullptr;
                llvm::Value *count = nullptr;
                if (is_slice) {
                    first = builder_.CreateExtractValue(value, 0);
                    count = builder_.CreateExtractValue(value, 1);
                } else {
                    llvm::AllocaInst *held = builder_.CreateAlloca(lowered);
                    builder_.CreateStore(value, held);
                    first = held;
                    count = builder_.getInt64(static_cast<const sema::ArrayType &>(type).length);
                }
                add_text("{");
                llvm::BasicBlock *entry = builder_.GetInsertBlock();
                auto *loop = llvm::BasicBlock::Create(context_, "loop", function);
                auto *body = llvm::BasicBlock::Create(context_, "body", function);
                auto *gap = llvm::BasicBlock::Create(context_, "gap", function);
                auto *show = llvm::BasicBlock::Create(context_, "show", function);
                auto *done = llvm::BasicBlock::Create(context_, "done", function);
                builder_.CreateBr(loop);
                builder_.SetInsertPoint(loop);
                llvm::PHINode *at = builder_.CreatePHI(i64, 2, "at");
                at->addIncoming(builder_.getInt64(0), entry);
                builder_.CreateCondBr(builder_.CreateICmpULT(at, count), body, done);
                builder_.SetInsertPoint(body);
                builder_.CreateCondBr(builder_.CreateICmpEQ(at, builder_.getInt64(0)), show, gap);
                builder_.SetInsertPoint(gap);
                add_text(", ");
                builder_.CreateBr(show);
                builder_.SetInsertPoint(show);
                llvm::Type *element_type = types_.lower(element);
                llvm::Value *item = builder_.CreateLoad(element_type, builder_.CreateGEP(element_type, first, at));
                emit_format_text(text_builder, item, element, std::nullopt, true);
                at->addIncoming(builder_.CreateAdd(at, builder_.getInt64(1)), builder_.GetInsertBlock());
                builder_.CreateBr(loop);
                builder_.SetInsertPoint(done);
                add_text("}");
                break;
            }
            case Type::Kind::Tuple: {
                const auto &tuple = static_cast<const sema::TupleType &>(type);
                add_text("(");
                for (std::size_t i = 0; i < tuple.elements.size(); ++i) {
                    if (i > 0) add_text(", ");
                    emit_format_text(text_builder, builder_.CreateExtractValue(value, {static_cast<unsigned>(i)}), *tuple.elements[i],
                                     std::nullopt, true);
                }
                add_text(")");
                break;
            }
            case Type::Kind::Struct: {
                const auto &structure = static_cast<const sema::StructType &>(type);
                add_text(structure.decl.name);
                if (structure.fields.empty()) break;
                add_text(" { ");
                for (std::size_t i = 0; i < structure.fields.size(); ++i) {
                    if (i > 0) add_text(", ");
                    add_text(std::format("{}: ", structure.fields[i].name));
                    emit_format_text(text_builder, builder_.CreateExtractValue(value, {static_cast<unsigned>(i)}),
                                     *structure.fields[i].type, std::nullopt, true);
                }
                add_text(" }");
                break;
            }
            default:
                break;
        }
        builder_.CreateRetVoid();
        return function;
    }

    llvm::Function *CodeGen::builder_method(std::string_view name) {
        const auto known = builder_methods_.find(name);
        if (known != builder_methods_.end()) return known->second;

        llvm::Function *found = nullptr;
        if (runtime_) {
            for (const auto &decl : runtime_->decls) {
                const auto *extend = ast::as<ast::ExtendDecl>(decl.get());
                const auto *type = extend && extend->type ? ast::as<ast::NamedType>(extend->type.get()) : nullptr;
                if (!type || type->path.size() != 1 || type->path[0] != "Builder") continue;
                for (const auto &method : extend->functions) {
                    if (!method || method->name != name) continue;
                    const auto function = functions_.find(method.get());
                    if (function != functions_.end()) found = function->second;
                }
            }
        }
        if (!found) {
            diags_.report(Diagnostic::error("internal", std::format("string::Builder has no '{}', which f-strings need", name))
                              .because("esl/string.elz didn't load, or is from another version of eliz"));
        }
        builder_methods_[name] = found;
        return found;
    }

    // The values in an array on the stack, and a slice of it: only valid in this function
    llvm::Value *CodeGen::make_slice(const Type &element, std::span<llvm::Value *const> values) {
        llvm::Type *slice_type = llvm::StructType::get(context_, {llvm::PointerType::getUnqual(context_), llvm::Type::getInt64Ty(context_)});
        llvm::Value *count = llvm::ConstantInt::get(llvm::Type::getInt64Ty(context_), values.size());
        if (values.empty()) {
            llvm::Value *slice = llvm::UndefValue::get(slice_type);
            slice = builder_.CreateInsertValue(slice, llvm::ConstantPointerNull::get(llvm::PointerType::getUnqual(context_)), {0});
            return builder_.CreateInsertValue(slice, count, {1});
        }

        llvm::Type *array_type = llvm::ArrayType::get(types_.lower(element), values.size());
        llvm::AllocaInst *array = create_local(array_type, "elements");
        for (std::size_t i = 0; i < values.size(); ++i)
            builder_.CreateStore(values[i], builder_.CreateConstInBoundsGEP2_64(array_type, array, 0, i));

        llvm::Value *slice = llvm::UndefValue::get(slice_type);
        slice = builder_.CreateInsertValue(slice, array, {0});
        return builder_.CreateInsertValue(slice, count, {1});
    }

    llvm::Value *CodeGen::make_str(llvm::Value *bytes, llvm::Value *count) {
        llvm::Type *str_type = llvm::StructType::get(context_, {llvm::PointerType::getUnqual(context_), llvm::Type::getInt64Ty(context_)});
        llvm::Value *value = builder_.CreateInsertValue(llvm::UndefValue::get(str_type), bytes, {0});
        return builder_.CreateInsertValue(value, count, {1});
    }

    llvm::Value *CodeGen::c_string_to_str(llvm::Value *c_string) {
        auto *pointer = llvm::PointerType::getUnqual(context_);
        auto *i64 = llvm::Type::getInt64Ty(context_);
        llvm::Value *count = builder_.CreateCall(c_function("strlen", i64, {pointer}), {c_string});
        return make_str(c_string, count);
    }

    // ---- memory -----------------------------------------------------------------------------------

    llvm::Value *CodeGen::str_length(llvm::Value *text) {
        llvm::Value *length = builder_.CreateExtractValue(text, 1);
        return builder_.CreateAnd(length, llvm::ConstantInt::get(llvm::Type::getInt64Ty(context_), ~owned_bit));
    }

    void CodeGen::drop(llvm::Value *address, const Type &type) {
        builder_.CreateCall(drop_function(type), {address});
    }

    // A str frees its bytes if it owns them. A struct runs its own drop first, if it has one,
    // while its fields are still there, then drops each field; arrays and tuples drop each element.
    llvm::Function *CodeGen::drop_function(const Type &type) {
        if (const auto known = drop_functions_.find(&type); known != drop_functions_.end()) return known->second;

        auto *pointer = llvm::PointerType::getUnqual(context_);
        auto *i64 = llvm::Type::getInt64Ty(context_);
        auto *function = llvm::Function::Create(llvm::FunctionType::get(llvm::Type::getVoidTy(context_), {pointer}, false),
                                                llvm::Function::InternalLinkage, "eliz.drop." + sema::to_string(type), module_.get());
        drop_functions_[&type] = function; // first, so a struct holding a pointer to its own type finds it
        llvm::Value *address = function->getArg(0);
        llvm::Type *lowered = types_.lower(type);

        llvm::IRBuilder<> build(llvm::BasicBlock::Create(context_, "entry", function));
        const auto drop_part = [&](const Type &part, llvm::Value *part_address) {
            if (checker_.needs_drop(&part)) build.CreateCall(drop_function(part), {part_address});
        };

        switch (type.kind) {
            case Type::Kind::Str: {
                auto *free_it = llvm::BasicBlock::Create(context_, "free", function);
                auto *done = llvm::BasicBlock::Create(context_, "done", function);
                llvm::Value *text = build.CreateLoad(lowered, address);
                llvm::Value *owns = build.CreateICmpSLT(build.CreateExtractValue(text, 1), llvm::ConstantInt::get(i64, 0)); // the top bit
                build.CreateCondBr(owns, free_it, done);
                build.SetInsertPoint(free_it);
                build.CreateCall(c_function("free", llvm::Type::getVoidTy(context_), {pointer}), {build.CreateExtractValue(text, 0)});
                build.CreateBr(done);
                build.SetInsertPoint(done);
                break;
            }
            case Type::Kind::Struct: {
                const auto &structure = static_cast<const sema::StructType &>(type);
                if (const sema::Instance *own = checker_.drop_instance(&type)) {
                    build.CreateCall(instance_functions_.at(own), {address});
                } else if (const ast::FunctionDecl *own = checker_.drop_method(&type)) {
                    if (const auto found = functions_.find(own); found != functions_.end()) build.CreateCall(found->second, {address});
                }
                for (std::size_t i = 0; i < structure.fields.size(); ++i)
                    drop_part(*structure.fields[i].type, build.CreateStructGEP(lowered, address, static_cast<unsigned>(i)));
                break;
            }
            case Type::Kind::Tuple: {
                const auto &tuple = static_cast<const sema::TupleType &>(type);
                for (std::size_t i = 0; i < tuple.elements.size(); ++i)
                    drop_part(*tuple.elements[i], build.CreateStructGEP(lowered, address, static_cast<unsigned>(i)));
                break;
            }
            case Type::Kind::Array: {
                const auto &array = static_cast<const sema::ArrayType &>(type);
                for (std::uint64_t i = 0; i < array.length; ++i)
                    drop_part(*array.element, build.CreateConstInBoundsGEP2_64(lowered, address, 0, i));
                break;
            }
            case Type::Kind::Union:
                drop_union(build, function, address, static_cast<const sema::UnionType &>(type));
                break;
            case Type::Kind::Interface:
                drop_interface(build, function, address, static_cast<const sema::InterfaceType &>(type));
                break;
            case Type::Kind::Function: {
                // one user fewer of what a lambda took; the last one frees it
                auto *free_it = llvm::BasicBlock::Create(context_, "last", function);
                auto *shared = llvm::BasicBlock::Create(context_, "shared", function);
                auto *done = llvm::BasicBlock::Create(context_, "done", function);
                llvm::Value *taken = build.CreateExtractValue(build.CreateLoad(lowered, address), 1);
                build.CreateCondBr(build.CreateIsNull(taken), done, shared);
                build.SetInsertPoint(shared);
                llvm::Value *users = build.CreateSub(build.CreateLoad(i64, taken), llvm::ConstantInt::get(i64, 1));
                build.CreateStore(users, taken);
                build.CreateCondBr(build.CreateICmpEQ(users, llvm::ConstantInt::get(i64, 0)), free_it, done);
                build.SetInsertPoint(free_it);
                llvm::Value *dropper = build.CreateLoad(pointer, build.CreateConstGEP1_64(i64, taken, 1));
                build.CreateCall(llvm::FunctionType::get(llvm::Type::getVoidTy(context_), {pointer}, false), dropper, {taken});
                build.CreateBr(done);
                build.SetInsertPoint(done);
                break;
            }
            default:
                break;
        }
        build.CreateRetVoid();
        return function;
    }

    // A str that owns its bytes gets its own copy of them; one that borrows them, such as a
    // literal, can share them. Structs, tuples and arrays copy each part that owns memory.
    llvm::Function *CodeGen::copy_function(const Type &type) {
        if (const auto known = copy_functions_.find(&type); known != copy_functions_.end()) return known->second;

        auto *pointer = llvm::PointerType::getUnqual(context_);
        auto *i64 = llvm::Type::getInt64Ty(context_);
        llvm::Type *lowered = types_.lower(type);
        auto *function = llvm::Function::Create(llvm::FunctionType::get(lowered, {pointer}, false), llvm::Function::InternalLinkage,
                                                "eliz.copy." + sema::to_string(type), module_.get());
        copy_functions_[&type] = function;
        llvm::Value *address = function->getArg(0);

        llvm::IRBuilder<> build(llvm::BasicBlock::Create(context_, "entry", function));
        llvm::Value *value = build.CreateLoad(lowered, address);
        // a struct with a funct copy(self) of its own, such as a List inside a tuple being copied
        if (const auto own = type.kind == Type::Kind::Struct ? checker_.copy_method(&type) : std::nullopt) {
            llvm::Function *copy = own->instance ? instance_functions_.at(own->instance) : functions_.at(own->method);
            build.CreateRet(build.CreateCall(copy, {own->method->params.front().by_reference ? address : value}));
            return function;
        }
        const auto copy_part = [&](const Type &part, llvm::Value *part_address, unsigned index) {
            if (checker_.needs_drop(&part)) value = build.CreateInsertValue(value, build.CreateCall(copy_function(part), {part_address}), {index});
        };

        switch (type.kind) {
            case Type::Kind::Str: {
                llvm::BasicBlock *entry = build.GetInsertBlock();
                auto *own_copy = llvm::BasicBlock::Create(context_, "own_copy", function);
                auto *done = llvm::BasicBlock::Create(context_, "done", function);
                llvm::Value *length_and_bit = build.CreateExtractValue(value, 1);
                build.CreateCondBr(build.CreateICmpSLT(length_and_bit, llvm::ConstantInt::get(i64, 0)), own_copy, done);

                build.SetInsertPoint(own_copy);
                llvm::Value *length = build.CreateAnd(length_and_bit, llvm::ConstantInt::get(i64, ~owned_bit));
                llvm::Value *bytes = build.CreateCall(c_function("malloc", pointer, {i64}), {build.CreateAdd(length, llvm::ConstantInt::get(i64, 1))});
                build.CreateCall(c_function("memcpy", pointer, {pointer, pointer, i64}), {bytes, build.CreateExtractValue(value, 0), length});
                build.CreateStore(llvm::ConstantInt::get(llvm::Type::getInt8Ty(context_), 0),
                                  build.CreateInBoundsGEP(llvm::Type::getInt8Ty(context_), bytes, length)); // still a C string
                llvm::Value *copied = build.CreateInsertValue(value, bytes, {0});
                build.CreateBr(done);

                build.SetInsertPoint(done);
                llvm::PHINode *result = build.CreatePHI(lowered, 2);
                result->addIncoming(value, entry);
                result->addIncoming(copied, own_copy);
                build.CreateRet(result);
                return function;
            }
            case Type::Kind::Struct: {
                const auto &structure = static_cast<const sema::StructType &>(type);
                for (std::size_t i = 0; i < structure.fields.size(); ++i) {
                    const auto index = static_cast<unsigned>(i);
                    copy_part(*structure.fields[i].type, build.CreateStructGEP(lowered, address, index), index);
                }
                break;
            }
            case Type::Kind::Tuple: {
                const auto &tuple = static_cast<const sema::TupleType &>(type);
                for (std::size_t i = 0; i < tuple.elements.size(); ++i) {
                    const auto index = static_cast<unsigned>(i);
                    copy_part(*tuple.elements[i], build.CreateStructGEP(lowered, address, index), index);
                }
                break;
            }
            case Type::Kind::Array: {
                const auto &array = static_cast<const sema::ArrayType &>(type);
                for (std::uint64_t i = 0; i < array.length; ++i)
                    copy_part(*array.element, build.CreateConstInBoundsGEP2_64(lowered, address, 0, i), static_cast<unsigned>(i));
                break;
            }
            case Type::Kind::Union:
                value = copy_union(build, function, address, static_cast<const sema::UnionType &>(type));
                break;
            case Type::Kind::Interface:
                value = copy_interface(build, function, value);
                break;
            case Type::Kind::Function: {
                // a copy is one more user of the same things
                auto *shared = llvm::BasicBlock::Create(context_, "shared", function);
                auto *done = llvm::BasicBlock::Create(context_, "done", function);
                llvm::Value *taken = build.CreateExtractValue(value, 1);
                build.CreateCondBr(build.CreateIsNull(taken), done, shared);
                build.SetInsertPoint(shared);
                build.CreateStore(build.CreateAdd(build.CreateLoad(i64, taken), llvm::ConstantInt::get(i64, 1)), taken);
                build.CreateBr(done);
                build.SetInsertPoint(done);
                break;
            }
            default:
                break;
        }
        build.CreateRet(value);
        return function;
    }

    // Functions the library declares with #(builtin), whose bodies only the compiler can write
    void CodeGen::define_builtin(const ast::FunctionDecl &function, llvm::Function *into) {
        llvm::IRBuilder<> build(llvm::BasicBlock::Create(context_, "entry", into));
        if (function.name == "owned_str") {
            // owned_str(bytes, count): a str that frees its bytes when it's dropped
            llvm::Value *length = build.CreateOr(into->getArg(1), llvm::ConstantInt::get(llvm::Type::getInt64Ty(context_), owned_bit));
            llvm::Value *text = llvm::UndefValue::get(into->getReturnType());
            text = build.CreateInsertValue(text, into->getArg(0), {0});
            build.CreateRet(build.CreateInsertValue(text, length, {1}));
            return;
        }
        if (function.name == "last_error") {
            // errno is a macro in C; each C library keeps it behind a function of its own
            const llvm::Triple host(llvm::sys::getProcessTriple());
            const char *where = host.isOSDarwin() ? "__error" : host.isOSWindows() ? "_errno" : "__errno_location";
            auto *pointer = llvm::PointerType::getUnqual(context_);
            llvm::Value *address = build.CreateCall(c_function(where, pointer, {}), {});
            build.CreateRet(build.CreateLoad(llvm::Type::getInt32Ty(context_), address));
            return;
        }
        if (function.name == "wait") {
            // wait(nanoseconds): Windows has no nanosleep, so there it's Sleep, in milliseconds
            const llvm::Triple host(llvm::sys::getProcessTriple());
            llvm::Type *i32 = llvm::Type::getInt32Ty(context_);
            llvm::Type *i64 = llvm::Type::getInt64Ty(context_);
            llvm::Value *nanoseconds = into->getArg(0);
            if (host.isOSWindows()) {
                llvm::Value *milliseconds = build.CreateSDiv(nanoseconds, llvm::ConstantInt::get(i64, 1000000));
                build.CreateCall(c_function("Sleep", llvm::Type::getVoidTy(context_), {i32}),
                                 {build.CreateTrunc(milliseconds, i32)});
            } else {
                auto *timespec = llvm::StructType::get(context_, {i64, i64});
                llvm::Value *wanted = build.CreateAlloca(timespec);
                llvm::Value *billion = llvm::ConstantInt::get(i64, 1000000000);
                build.CreateStore(build.CreateSDiv(nanoseconds, billion), build.CreateStructGEP(timespec, wanted, 0));
                build.CreateStore(build.CreateSRem(nanoseconds, billion), build.CreateStructGEP(timespec, wanted, 1));
                auto *pointer = llvm::PointerType::getUnqual(context_);
                build.CreateCall(c_function("nanosleep", i32, {pointer, pointer}),
                                 {wanted, llvm::ConstantPointerNull::get(pointer)});
            }
            build.CreateRetVoid();
            return;
        }
        diags_.report(Diagnostic::error("unknown-builtin", std::format("'{}' isn't a builtin the compiler knows", function.name))
                          .primary(function.name_location)
                          .because("#(builtin) is for the standard library's functions that only the compiler can write"));
        build.CreateUnreachable();
    }

    // The generic builtins, which work on memory holding values of any type: what List is made of
    void CodeGen::define_builtin_instance(const sema::Instance &instance, llvm::Function *into) {
        const ast::FunctionDecl &function = *instance.decl;
        llvm::IRBuilder<> build(llvm::BasicBlock::Create(context_, "entry", into));
        const Type &item = *instance.type_args.front();
        llvm::Type *lowered = types_.lower(item);
        llvm::Type *i64 = llvm::Type::getInt64Ty(context_);

        if (function.name == "size_of") { // size_of!<T>(): the bytes one T takes, in a list of them
            build.CreateRet(llvm::ConstantInt::get(i64, layout_.getTypeAllocSize(lowered)));
            return;
        }
        if (function.name == "put") { // put(items, at, value): value goes there, and whatever was there is forgotten
            build.CreateStore(into->getArg(2), build.CreateGEP(lowered, into->getArg(0), into->getArg(1)));
            build.CreateRetVoid();
            return;
        }
        if (function.name == "take") { // take(items, at): the value comes out, and the place is left as empty
            build.CreateRet(build.CreateLoad(lowered, build.CreateGEP(lowered, into->getArg(0), into->getArg(1))));
            return;
        }
        if (function.name == "drop_items") { // drop_items(items, count): each value dropped, in order
            if (checker_.needs_drop(&item)) {
                llvm::BasicBlock *entry = build.GetInsertBlock();
                auto *loop = llvm::BasicBlock::Create(context_, "loop", into);
                auto *body = llvm::BasicBlock::Create(context_, "body", into);
                auto *done = llvm::BasicBlock::Create(context_, "done", into);
                build.CreateBr(loop);
                build.SetInsertPoint(loop);
                llvm::PHINode *at = build.CreatePHI(i64, 2, "at");
                at->addIncoming(llvm::ConstantInt::get(i64, 0), entry);
                build.CreateCondBr(build.CreateICmpULT(at, into->getArg(1)), body, done);
                build.SetInsertPoint(body);
                build.CreateCall(drop_function(item), {build.CreateGEP(lowered, into->getArg(0), at)});
                at->addIncoming(build.CreateAdd(at, llvm::ConstantInt::get(i64, 1)), body);
                build.CreateBr(loop);
                build.SetInsertPoint(done);
            }
            build.CreateRetVoid();
            return;
        }
        if (function.name == "hash") { // hash(value): a well-mixed u64, for a Map to find its place by
            llvm::Value *value = into->getArg(0);
            llvm::Value *bits = nullptr;
            if (item.kind == Type::Kind::Str) {
                // FNV-1a, a byte at a time
                llvm::Value *bytes = build.CreateExtractValue(value, 0);
                llvm::Value *length = build.CreateAnd(build.CreateExtractValue(value, 1), llvm::ConstantInt::get(i64, ~owned_bit));
                llvm::BasicBlock *entry = build.GetInsertBlock();
                auto *loop = llvm::BasicBlock::Create(context_, "loop", into);
                auto *body = llvm::BasicBlock::Create(context_, "body", into);
                auto *done = llvm::BasicBlock::Create(context_, "done", into);
                build.CreateBr(loop);
                build.SetInsertPoint(loop);
                llvm::PHINode *at = build.CreatePHI(i64, 2, "at");
                llvm::PHINode *mixed = build.CreatePHI(i64, 2, "mixed");
                at->addIncoming(build.getInt64(0), entry);
                mixed->addIncoming(build.getInt64(0xcbf29ce484222325), entry);
                build.CreateCondBr(build.CreateICmpULT(at, length), body, done);
                build.SetInsertPoint(body);
                llvm::Value *byte = build.CreateLoad(build.getInt8Ty(), build.CreateGEP(build.getInt8Ty(), bytes, at));
                llvm::Value *next = build.CreateMul(build.CreateXor(mixed, build.CreateZExt(byte, i64)), build.getInt64(0x100000001b3));
                at->addIncoming(build.CreateAdd(at, build.getInt64(1)), body);
                mixed->addIncoming(next, body);
                build.CreateBr(loop);
                build.SetInsertPoint(done);
                bits = mixed;
            } else {
                bits = build.CreateZExtOrTrunc(value, i64);
            }
            // splitmix64's last steps, so nearby numbers land far apart
            llvm::Value *z = build.CreateAdd(bits, build.getInt64(0x9E3779B97F4A7C15));
            z = build.CreateMul(build.CreateXor(z, build.CreateLShr(z, 30)), build.getInt64(0xBF58476D1CE4E5B9));
            z = build.CreateMul(build.CreateXor(z, build.CreateLShr(z, 27)), build.getInt64(0x94D049BB133111EB));
            build.CreateRet(build.CreateXor(z, build.CreateLShr(z, 31)));
            return;
        }
        define_builtin(function, into); // not a generic one the compiler knows
    }

    // ---- conversions ------------------------------------------------------------------------------

    llvm::Value *CodeGen::convert(llvm::Value *value, const Type &from, const Type &to) {
        if (&from == &to) return value;
        if (interface_place(from, to)) return keep_as_interface(value, from, to, false);
        if (to.kind == Type::Kind::Union) {
            const auto &into = static_cast<const sema::UnionType &>(to);
            if (from.kind == Type::Kind::Union) return convert_union(value, static_cast<const sema::UnionType &>(from), into);
            return wrap_in_union(value, from, into);
        }
        llvm::Type *target = types_.lower(to);
        const bool from_float = from.kind == Type::Kind::Float;
        const bool to_float = to.kind == Type::Kind::Float;

        if (is_integer_like(from) && is_integer_like(to)) return builder_.CreateIntCast(value, target, is_signed(from));
        if (is_integer_like(from) && to_float)
            return is_signed(from) ? builder_.CreateSIToFP(value, target) : builder_.CreateUIToFP(value, target);
        if (from_float && is_integer_like(to))
            return is_signed(to) ? builder_.CreateFPToSI(value, target) : builder_.CreateFPToUI(value, target);
        if (from_float && to_float) return builder_.CreateFPCast(value, target);
        if (from.kind == Type::Kind::Pointer && to.kind == Type::Kind::Str) return c_string_to_str(value);
        return value; // pointers are all one LLVM type
    }

    llvm::Value *CodeGen::to_index(llvm::Value *value, const Type &type) {
        return builder_.CreateIntCast(value, llvm::Type::getInt64Ty(context_), is_signed(type));
    }

    llvm::FunctionCallee CodeGen::c_function(std::string_view name, llvm::Type *result, std::vector<llvm::Type *> params) {
        return module_->getOrInsertFunction(name, llvm::FunctionType::get(result, params, false));
    }

    // Two str are equal when they have the same length and the same bytes. The lengths are
    // compared first, so memcmp never reads past the shorter one.
    llvm::Function *CodeGen::str_equal() {
        if (str_equal_) return str_equal_;

        auto *pointer = llvm::PointerType::getUnqual(context_);
        auto *i64 = llvm::Type::getInt64Ty(context_);
        auto *i1 = llvm::Type::getInt1Ty(context_);
        auto *i32 = llvm::Type::getInt32Ty(context_);
        auto *str_type = llvm::StructType::get(context_, {pointer, i64});
        str_equal_ = llvm::Function::Create(llvm::FunctionType::get(i1, {str_type, str_type}, false),
                                            llvm::Function::InternalLinkage, "eliz.str_equal", module_.get());

        llvm::IRBuilder<> build(context_);
        auto *entry = llvm::BasicBlock::Create(context_, "entry", str_equal_);
        auto *compare = llvm::BasicBlock::Create(context_, "compare", str_equal_);
        auto *done = llvm::BasicBlock::Create(context_, "done", str_equal_);

        build.SetInsertPoint(entry);
        llvm::Value *a = str_equal_->getArg(0);
        llvm::Value *b = str_equal_->getArg(1);
        // the top bit only says who frees the bytes, so it's left out of the lengths
        llvm::Value *mask = llvm::ConstantInt::get(i64, ~owned_bit);
        llvm::Value *length = build.CreateAnd(build.CreateExtractValue(a, 1), mask);
        llvm::Value *other_length = build.CreateAnd(build.CreateExtractValue(b, 1), mask);
        build.CreateCondBr(build.CreateICmpEQ(length, other_length), compare, done);

        build.SetInsertPoint(compare);
        const llvm::FunctionCallee memcmp = c_function("memcmp", i32, {pointer, pointer, i64});
        llvm::Value *difference = build.CreateCall(memcmp, {build.CreateExtractValue(a, 0), build.CreateExtractValue(b, 0), length});
        llvm::Value *same_bytes = build.CreateICmpEQ(difference, llvm::ConstantInt::get(i32, 0));
        build.CreateBr(done);

        build.SetInsertPoint(done);
        llvm::PHINode *result = build.CreatePHI(i1, 2);
        result->addIncoming(llvm::ConstantInt::get(i1, 0), entry);
        result->addIncoming(same_bytes, compare);
        build.CreateRet(result);
        return str_equal_;
    }

    void CodeGen::report_unsupported(std::string_view what, SourceLocation at) {
        diags_.report(Diagnostic::error("not-supported", std::format("{} can't be compiled yet", what))
                          .primary(at)
                          .because("they're checked, but making machine code for them comes later"));
    }
} // namespace eliz::codegen
