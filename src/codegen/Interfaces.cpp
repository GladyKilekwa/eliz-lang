// Interfaces as types: a Shape is where its value is, and a table of what to call for it.
//
// The table is [drop, copy, then each of the interface's functions that take self]. A Shape
// kept somewhere owns memory of its own for its value; one only lent to a function points at a
// copy on the caller's stack, which the callee never drops.
#include "codegen/CodeGen.h"
#include <algorithm>

namespace eliz::codegen {
    using sema::Type;

    namespace {
        constexpr unsigned first_method = 2; // after drop and copy
    }

    // Square kept as a Shape, or as a ?Shape: the Shape it goes in, or null when it's no such thing
    const sema::InterfaceType *CodeGen::interface_place(const Type &from, const Type &to) const {
        if (from.kind != Type::Kind::Struct) return nullptr;
        const auto fits = [&](const Type &place) -> const sema::InterfaceType * {
            if (place.kind != Type::Kind::Interface) return nullptr;
            const auto &interface = static_cast<const sema::InterfaceType &>(place);
            return checker_.has_interface_table(&from, interface) ? &interface : nullptr;
        };
        if (const auto *interface = fits(to)) return interface;
        if (to.kind != Type::Kind::Union) return nullptr;
        for (const Type *part : static_cast<const sema::UnionType &>(to).parts)
            if (const auto *interface = fits(*part)) return interface;
        return nullptr;
    }

    llvm::Value *CodeGen::keep_as_interface(llvm::Value *value, const Type &from, const Type &to, bool lent) {
        const sema::InterfaceType &interface = *interface_place(from, to);
        llvm::Type *lowered = types_.lower(from);
        llvm::Value *place = nullptr;
        if (lent) {
            place = create_local(lowered, "lent");
        } else {
            // at least a byte, so an empty struct's place isn't null, which means nothing is held
            const std::uint64_t size = std::max<std::uint64_t>(module_->getDataLayout().getTypeAllocSize(lowered), 1);
            place = builder_.CreateCall(c_function("malloc", builder_.getPtrTy(), {builder_.getInt64Ty()}), {builder_.getInt64(size)});
        }
        builder_.CreateStore(value, place);
        llvm::Value *kept = llvm::UndefValue::get(types_.lower(interface));
        kept = builder_.CreateInsertValue(kept, place, {0});
        kept = builder_.CreateInsertValue(kept, interface_table(from, interface), {1});
        if (&to == &interface) return kept;
        return wrap_in_union(kept, interface, static_cast<const sema::UnionType &>(to));
    }

    // An argument passed to a Shape parameter is only lent, so its copy goes on this stack
    llvm::Value *CodeGen::emit_argument(const ast::Expr &arg, const Type &param) {
        const Type &type = *type_of(arg);
        if (!interface_place(type, param) || checker_.store_of(arg, instance_)) return emit_value_as(arg, param);
        return keep_as_interface(emit_value(arg), type, param, true);
    }

    llvm::FunctionType *CodeGen::interface_method_type(const sema::FunctionType &type) {
        std::vector<llvm::Type *> params{builder_.getPtrTy()};
        for (std::size_t i = 1; i < type.params.size(); ++i) params.push_back(types_.lower(*type.params[i]));
        return llvm::FunctionType::get(types_.lower(*type.result), params, false);
    }

    llvm::Constant *CodeGen::interface_table(const Type &from, const sema::InterfaceType &interface) {
        const auto key = std::pair{&from, &interface};
        if (const auto known = interface_tables_.find(key); known != interface_tables_.end()) return known->second;

        auto *pointer = builder_.getPtrTy();
        const std::string name = sema::to_string(from) + "." + std::string(interface.decl.name);
        std::vector<llvm::Constant *> entries;

        // drop: what the value owns, then its place
        auto *drop = llvm::Function::Create(llvm::FunctionType::get(builder_.getVoidTy(), {pointer}, false),
                                            llvm::Function::InternalLinkage, "eliz.interface_drop." + name, module_.get());
        {
            llvm::IRBuilder<> build(llvm::BasicBlock::Create(context_, "entry", drop));
            if (checker_.needs_drop(&from)) build.CreateCall(drop_function(from), {drop->getArg(0)});
            build.CreateCall(c_function("free", builder_.getVoidTy(), {pointer}), {drop->getArg(0)});
            build.CreateRetVoid();
        }
        entries.push_back(drop);

        // copy: a place of its own, holding a copy
        auto *copy = llvm::Function::Create(llvm::FunctionType::get(pointer, {pointer}, false), llvm::Function::InternalLinkage,
                                            "eliz.interface_copy." + name, module_.get());
        {
            llvm::IRBuilder<> build(llvm::BasicBlock::Create(context_, "entry", copy));
            llvm::Type *lowered = types_.lower(from);
            const std::uint64_t size = std::max<std::uint64_t>(module_->getDataLayout().getTypeAllocSize(lowered), 1);
            llvm::Value *place = build.CreateCall(c_function("malloc", pointer, {build.getInt64Ty()}), {build.getInt64(size)});
            llvm::Value *value = nullptr;
            if (checker_.needs_drop(&from)) value = build.CreateCall(copy_function(from), {copy->getArg(0)});
            else value = build.CreateLoad(lowered, copy->getArg(0));
            build.CreateStore(value, place);
            build.CreateRet(place);
        }
        entries.push_back(copy);

        // each function: the value's own, given self from the place
        const auto &table = checker_.interface_table(&from, interface);
        const auto required = sema::Checker::interface_methods(interface.decl);
        for (std::size_t i = 0; i < table.size(); ++i) {
            const sema::StructMethod &own = table[i];
            llvm::Function *target = own.instance ? instance_functions_.at(own.instance) : functions_.at(own.method);
            const auto &shape = static_cast<const sema::FunctionType &>(*type_of(*required[i]));
            auto *forward = llvm::Function::Create(interface_method_type(shape), llvm::Function::InternalLinkage,
                                                   "eliz.interface." + name + "." + std::string(own.method->name), module_.get());
            llvm::IRBuilder<> build(llvm::BasicBlock::Create(context_, "entry", forward));
            std::vector<llvm::Value *> args;
            llvm::Value *place = forward->getArg(0);
            args.push_back(own.method->params.front().by_reference ? place : build.CreateLoad(types_.lower(from), place));
            for (unsigned arg = 1; arg < forward->arg_size(); ++arg) args.push_back(forward->getArg(arg));
            llvm::Value *result = build.CreateCall(target, args);
            if (forward->getReturnType()->isVoidTy()) build.CreateRetVoid();
            else build.CreateRet(result);
            entries.push_back(forward);
        }

        auto *array_type = llvm::ArrayType::get(pointer, entries.size());
        auto *global = new llvm::GlobalVariable(*module_, array_type, true, llvm::GlobalValue::InternalLinkage,
                                                llvm::ConstantArray::get(array_type, entries), "eliz.table." + name);
        interface_tables_[key] = global;
        return global;
    }

    // s.area(): the function in s's table, given where s's value is
    llvm::Value *CodeGen::emit_interface_call(const ast::CallExpr &call, std::size_t index) {
        const auto &member = *ast::as<ast::MemberExpr>(call.callee.get());
        const Type &object = *type_of(*member.object);
        llvm::Value *value = emit_value(*member.object);
        if (object.kind == Type::Kind::Pointer)
            value = builder_.CreateLoad(types_.lower(*static_cast<const sema::PointerType &>(object).pointee), value);

        const auto &type = static_cast<const sema::FunctionType &>(*type_of(member));
        llvm::Value *table = builder_.CreateExtractValue(value, 1);
        llvm::Value *slot = builder_.CreateConstInBoundsGEP1_64(builder_.getPtrTy(), table, first_method + index);
        llvm::Value *function = builder_.CreateLoad(builder_.getPtrTy(), slot);
        std::vector<llvm::Value *> args{builder_.CreateExtractValue(value, 0)};
        for (llvm::Value *arg : emit_arguments(call, type, 1)) args.push_back(arg);
        return builder_.CreateCall(interface_method_type(type), function, args);
    }

    // Dropping a Shape drops what it holds, unless it was handed on and holds nothing now
    void CodeGen::drop_interface(llvm::IRBuilder<> &build, llvm::Function *function, llvm::Value *address, const sema::InterfaceType &type) {
        llvm::Value *value = build.CreateLoad(types_.lower(type), address);
        llvm::Value *place = build.CreateExtractValue(value, 0);
        auto *holds = llvm::BasicBlock::Create(context_, "holds", function);
        auto *done = llvm::BasicBlock::Create(context_, "done", function);
        build.CreateCondBr(build.CreateIsNull(place), done, holds);
        build.SetInsertPoint(holds);
        llvm::Value *drop = build.CreateLoad(build.getPtrTy(), build.CreateExtractValue(value, 1));
        build.CreateCall(llvm::FunctionType::get(build.getVoidTy(), {build.getPtrTy()}, false), drop, {place});
        build.CreateBr(done);
        build.SetInsertPoint(done);
    }

    llvm::Value *CodeGen::copy_interface(llvm::IRBuilder<> &build, llvm::Function *function, llvm::Value *value) {
        llvm::Value *place = build.CreateExtractValue(value, 0);
        llvm::BasicBlock *before = build.GetInsertBlock();
        auto *holds = llvm::BasicBlock::Create(context_, "holds", function);
        auto *done = llvm::BasicBlock::Create(context_, "done", function);
        build.CreateCondBr(build.CreateIsNull(place), done, holds);
        build.SetInsertPoint(holds);
        llvm::Value *copy = build.CreateLoad(build.getPtrTy(), build.CreateConstInBoundsGEP1_64(build.getPtrTy(), build.CreateExtractValue(value, 1), 1));
        llvm::Value *copied = build.CreateInsertValue(value, build.CreateCall(llvm::FunctionType::get(build.getPtrTy(), {build.getPtrTy()}, false), copy, {place}), {0});
        build.CreateBr(done);
        build.SetInsertPoint(done);
        llvm::PHINode *result = build.CreatePHI(value->getType(), 2);
        result->addIncoming(value, before);
        result->addIncoming(copied, holds);
        return result;
    }
} // namespace eliz::codegen
