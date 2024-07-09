#pragma once

namespace eliz
{
    llvm::Value *ast::SubscriptExpr::codegen(CodegenContext cfg)
    {
        debug("--------- SUBSCRIPT --------");
        llvm::Value *obj = object->codegen(CodegenContext(false));
        llvm::Value *indice = index->codegen(CodegenContext());
        llvm::Value *memberPtr = nullptr;

        if (!indice)
        {
            ELLVM->errLog("Invalid index for subscript expression", index->position);
            exit(EXIT_FAILURE);
        }

        if (!obj)
        {
            ELLVM->errLog("Invalid object for accessing", object->position);
            exit(EXIT_FAILURE);
        }

        if (obj->getType()->getNonOpaquePointerElementType()->isStructTy())
        {
            llvm::Type *objType = obj->getType()->getNonOpaquePointerElementType();
            debug("[SubscriptExpr::codegen] The subscript object is a struct! (" + tyToStr(objType) + ")");
            llvm::Function *meth = nullptr;
            meth = structsMethods[objType].at(OVERLOADED_OP["SUBSCRIPT"]);

#ifdef DEBUG_MODE
            DEBUG << "\nList of methods for the " + tyToStr(objType) + " type:\n";
            for (auto p: structsMethods[objType]) {
                DEBUG << "  * " << (void*) p.second << ": " << p.first << "\n";
            }
#endif

            if (meth != nullptr)
            {
                debug("[SubscriptExpr::codegen] It has the subscript method! (" + tyToStr(objType) + ")");
                std::string _tmp;
                llvm::raw_string_ostream ro(_tmp);
                meth->print(ro);
                debug("Here is the overloaded method: \n" + ro.str() + "\n");
                if (!meth->isVarArg())
                {
                    if (!meth->arg_begin()->hasByRefAttr())
                        obj = ELLVM->builder->CreateLoad(objType, obj, "subscript.tmp.load");
                }
                debug("[SubscriptExpr::codegen] Okay, we're done. Now instead of GEPInst, we return a Call (" + tyToStr(objType) + ")");
                return ELLVM->builder->CreateCall(meth, {obj, indice}, "call.overload.subscript");
            }
        }

        // i8** (The variable pointer / obj)
        // i8*  (The pointer itself)
        // i8 <- Load this
        if (obj->getType()->getNonOpaquePointerElementType()->isPointerTy())
        {
            memberPtr = ELLVM->builder->CreateLoad(obj->getType()->getNonOpaquePointerElementType(), obj, "subscript.ptr.load");
            memberPtr = ELLVM->builder->CreateGEP(memberPtr->getType()->getNonOpaquePointerElementType(), memberPtr, indice, "subscript.ptr");
        }
        else
        {
            llvm::Value *indices[2] = {
                llvm::ConstantInt::get(*ELLVM->ctx, llvm::APInt(32, 0, true)),
                castTo(indice, ELLVM->builder->getInt32Ty(), index->position)};

            if (!indices[1])
            {
                ELLVM->errLog("Invalid index for subscript expression", position);
                exit(EXIT_FAILURE);
            }

            debug("--------- SUBSCRIPT MIDDLE ---------");
            memberPtr = ELLVM->builder->CreateGEP(obj->getType()->getNonOpaquePointerElementType(), obj, indices, "subscript.ptr");
        }

        if (!cfg.load)
            return memberPtr;

        debug("--------- SUBSCRIPT END --------");

        return ELLVM->builder->CreateLoad(memberPtr->getType()->getNonOpaquePointerElementType(), memberPtr, "subscript.load");
    }
} // namespace eliz
