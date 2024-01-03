#pragma once

namespace eliz
{
    llvm::Value *assign_expr::codegen(CodegenConfig cfg)
    {
        debug("START: assign_expr::codegen(CodegenConfig cfg)");
        llvm::Value *var = nullptr;
        var = assigne->codegen(CodegenConfig(false, nullptr, nullptr, {}, "", nullptr, true));

        if (!var)
        {
            ELLVM->errLog("The variable '" + stmtToStr(assigne) + "' has not been defined in this scope", position);
            exit(EXIT_FAILURE);
        }

        llvm::Value *toAssign = value->codegen(CodegenConfig(var->getType()->getNonOpaquePointerElementType()));

        if (toAssign->getType() != var->getType()->getNonOpaquePointerElementType())
        {
            ELLVM->warnLog("Value type (" + tyToStr(toAssign->getType()) + ") does not match with the assigne type (" + tyToStr(var->getType()->getNonOpaquePointerElementType()) + ")", value->position);
            toAssign = castTo(toAssign, var->getType()->getNonOpaquePointerElementType(), value->position);
        }

        if (!toAssign)
        {
            ELLVM->errLog("Undefined value to assign to the variable", position);
        }

        if (op.name == "EQ")
        {
            ELLVM->builder->CreateStore(toAssign, var);
        }
        else
        {
            ELLVM->errLog("Unsupported assignement operator: '" + op.value + "'", op.pos);
            exit(EXIT_FAILURE);
        }

        if (!cfg.load)
            return var;

        debug("END: assign_expr::codegen(CodegenConfig cfg)");
        return toAssign;
    }
} // namespace eliz
