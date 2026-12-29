#pragma once

namespace eliz
{
    llvm::Value *member_expr::codegen(CodegenContext cfg)
    {
        llvm::Value *obj = nullptr;
        obj = object->codegen(CodegenContext(false));

        if (!obj)
        {
            ELLVM->errLog("Could not access `" + tyToStr(obj->getType()->getNonOpaquePointerElementType()) + "` members", position);
            return nullptr;
        }

        if (structsFields.find(obj->getType()->getNonOpaquePointerElementType()) == structsFields.end())
        {
            ELLVM->errLog("The '" + tyToStr(obj->getType()->getNonOpaquePointerElementType()) + "' type has no members because it is neither a structure nor a class", this->object->position, (
                obj->getType()->getNonOpaquePointerElementType()->isPointerTy()
                ? std::optional<std::string>("Try to dereference it by changing '"+stmtToStr(this->object)+"' -> '(*"+stmtToStr(this->object)+")'")
                : std::nullopt
            ));
            exit(EXIT_FAILURE);
        }

        if (structsFields[obj->getType()->getNonOpaquePointerElementType()].find(bsc::getDerivedFromBase<expr, identifier_expr>(prop)->symbol) == structsFields[obj->getType()->getNonOpaquePointerElementType()].end())
        {
            ELLVM->errLog("'" + tyToStr(obj->getType()->getNonOpaquePointerElementType()) + "' has no member named '" + bsc::getDerivedFromBase<expr, identifier_expr>(prop)->symbol + "'", position);
            exit(EXIT_FAILURE);
        }
        const int memberIdx = structsFields[obj->getType()->getNonOpaquePointerElementType()][bsc::getDerivedFromBase<expr, identifier_expr>(prop)->symbol];
        llvm::Value *indices[2] = {
            llvm::ConstantInt::get(*ELLVM->ctx, llvm::APInt(32, 0, true)),
            llvm::ConstantInt::get(*ELLVM->ctx, llvm::APInt(32, memberIdx, true))};

        llvm::Value *memberPtr = ELLVM->builder->CreateGEP(obj->getType()->getNonOpaquePointerElementType(), obj, indices, "member.ptr");

        if (!cfg.load)
            return memberPtr;

        return ELLVM->builder->CreateLoad(memberPtr->getType()->getNonOpaquePointerElementType(), memberPtr, "member.load");
    }
} // namespace eliz
