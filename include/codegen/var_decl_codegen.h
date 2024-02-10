#pragma once

namespace eliz
{
    llvm::Value *var_decl_stmt::codegen(CodegenContext cfg)
    {
        debug("[START] var_decl_stmt::codegen()");
        if (!ELLVM->currFn && !this->is_global)
        {
            ELLVM->errLog("Variable declaration without scope.", position, "Try using the 'global' keyword before the declaration");
            exit(EXIT_FAILURE);
        }
        debug("[SECTION 0x0001] var_decl_stmt::codegen()");

        if (ELLVM->currScope != nullptr)
        {
            debug("[SECTION 0x0002] var_decl_stmt::codegen()");
            if (ELLVM->currScope->hasLocalVariable(identifier))
            {
                ELLVM->errLog("Variable name '" + identifier + "' already defined in this scope", position, "Try to change the name '" + identifier + "' to '" + identifier + "1'");
                exit(EXIT_FAILURE);
            }
        }

        debug("[SECTION 0x0003] var_decl_stmt::codegen()");

        llvm::Type *varTy = nullptr;
        llvm::Value *v = nullptr;

        if (value != nullptr && !this->is_global)
        {
            debug("[SECTION 0x0004] var_decl_stmt::codegen()");
            v = value->codegen(CodegenContext());
        }

        debug("[SECTION 0x0005] var_decl_stmt::codegen()");

        if (var_type != nullptr)
            varTy = getTyFromEType(var_type);
        else if (v != nullptr && !var_type)
            varTy = v->getType();
        else
        {
            ELLVM->warnLog("No type found for the variable '" + this->identifier + "'; defaulting to i32", this->position);
            varTy = ELLVM->builder->getInt32Ty();
        }

        debug("[VAR_DECL] SECTION 1: " + tyToStr(varTy));

        if (varTy->isVoidTy())
        {
            ELLVM->errLog("Invalid type (void) for a variable", this->position);
            exit(EXIT_FAILURE);
        }

        debug("[SECTION 0x0006] var_decl_stmt::codegen()");

        if (is_global)
        {
            debug("START: Global Variable");

            if (globalValues.count(identifier) == true)
            {
                ELLVM->errLog("Variable name '" + identifier + "' already defined", position, "Try to change the name '" + identifier + "' to '" + identifier + "1'");
                exit(EXIT_FAILURE);
            }

            llvm::GlobalVariable *gvar = new llvm::GlobalVariable(
                *ELLVM->module, varTy, is_constant, llvm::GlobalValue::ExternalLinkage,
                llvm::Constant::getNullValue(varTy), identifier);

            gvar->setAlignment(llvm::MaybeAlign(4));

            debug("SECTION 1: Global Variable");

            v = llvm::Constant::getNullValue(varTy);

            debug("SECTION 3: Global variable");
            auto elizvar = new eliz::Variable(static_cast<llvm::Value *>(gvar), identifier, true, v, is_constant, this->position);

            globalValues[identifier] = elizvar;
            if (this->value != nullptr) {
                futureInit[elizvar] = this->value;
            }
            debug("END: Global Variable");
            return gvar;
        }

        debug("[SECTION 0x0007] var_decl_stmt::codegen()");

        llvm::AllocaInst *alloca = ELLVM->createEntryBBAlloca(ELLVM->currFn, identifier, varTy);

        if (value != nullptr)
        {
            if (value->tag == INIT_LIST_EXPR)
            {
                if (!varTy->isStructTy() && !varTy->isArrayTy())
                {
                    ELLVM->errLog("Can only use initialization lists with Structs and Arrays", position);
                    exit(EXIT_FAILURE);
                }
                init_list_expr *initList = bsc::getDerivedFromBase<expr, init_list_expr>(value);
                unsigned int idx = 0;
                for (expr *e : initList->values)
                {
                    llvm::Value *indices[2] = {
                        llvm::ConstantInt::get(*ELLVM->ctx, llvm::APInt(32, 0, true)),
                        llvm::ConstantInt::get(*ELLVM->ctx, llvm::APInt(32, idx, true))};

                    llvm::Value *memberPtr = ELLVM->builder->CreateGEP(varTy, alloca, indices, "initlist.member.ptr");
                    llvm::Value *member = e->codegen(CodegenContext());

                    if (member->getType() != memberPtr->getType()->getNonOpaquePointerElementType())
                    {
                        ELLVM->warnLog("Value type (" + tyToStr(member->getType()) + ") does not match with the struct member type (" + tyToStr(memberPtr->getType()->getNonOpaquePointerElementType()) + ")", e->position);
                        member = castTo(member, memberPtr->getType()->getNonOpaquePointerElementType(), e->position);
                    }

                    ELLVM->builder->CreateStore(
                        member,
                        memberPtr);
                    idx++;
                }
            }
        }

        if (v != nullptr)
        {
            if (varTy != v->getType())
            {
                ELLVM->warnLog("Value type (" + tyToStr(v->getType()) + ") does not match with the variable type (" + tyToStr(varTy) + ")", value->position);
                v = castTo(v, varTy, value->position);
            }
        }

        if (varTy->isPointerTy() && !v)
            ELLVM->warnLog("Pointers must always be allocated or initialized, otherwise segmentation faults may occur", position);

        debug("[SECTION 1] var_decl_stmt::codegen()");

        ELLVM->currScope->addVar(new Variable(alloca, identifier, false, v, is_constant, this->position));

        debug("[SECTION 2] var_decl_stmt::codegen()");

        return alloca;
    }
} // namespace eliz
