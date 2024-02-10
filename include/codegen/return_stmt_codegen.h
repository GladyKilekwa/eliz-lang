#pragma once

namespace eliz
{
    llvm::Value *return_stmt::codegen(CodegenContext cfg)
    {
        debug("======= START: return_stmt::codegen(CodegenContext cfg) =======");
        llvm::Value *ret_value;

        debug("======= SECTION 1: return_stmt::codegen(CodegenContext cfg) =======");
        if (ELLVM->currFn->getReturnType()->isVoidTy())
        {
            debug("===== FN RET TYPE VOID : RETURN VOID ======");
            if (value != nullptr)
                ELLVM->warnLog("Unnecessary return value passed for a void function", this->value->position);

            return ELLVM->builder->CreateRet(nullptr);
        }

        debug("======= SECTION 2: return_stmt::codegen(CodegenContext cfg) =======");

        if (!value)
        {
            debug("===== FN RET VALUE NULL : GET NULLVALUE ======");
            return ELLVM->builder->CreateRet(llvm::Constant::getNullValue(ELLVM->currFn->getReturnType()));
        }

        debug("======= SECTION 3: return_stmt::codegen(CodegenContext cfg) =======");

        ret_value = value->codegen(CodegenContext(ELLVM->currFn->getReturnType()));

        debug("======= SECTION 4: return_stmt::codegen(CodegenContext cfg) =======");

        if (ret_value->getType() != ELLVM->currFn->getReturnType())
        {
            debug("======= SECTION 6: return_stmt::codegen(CodegenContext cfg) =======");
            ELLVM->warnLog("Return value type (" + tyToStr(ret_value->getType()) + ") does not match with the function return type (" + tyToStr(ELLVM->currFn->getReturnType()) + ")", value->position);
            debug("======= SECTION 7: return_stmt::codegen(CodegenContext cfg) =======");
        }

        debug("======= END: return_stmt::codegen(CodegenContext cfg) =======");

        return ELLVM->builder->CreateRet(castTo(ret_value, ELLVM->currFn->getReturnType(), this->value->position));
    }
} // namespace eliz
