#pragma once

namespace eliz
{
    llvm::Value *if_expr::codegen(CodegenContext cfg)
    {
        llvm::Value *condition = this->cond->codegen(CodegenContext());

        auto ThenBB = ELLVM->createBB("if.expr.then", ELLVM->currFn);
        auto ElseBB = ELLVM->createBB("if.expr.else", ELLVM->currFn);
        auto EndBB = ELLVM->createBB("if.expr.end", ELLVM->currFn);
        ELLVM->builder->CreateCondBr(condition, ThenBB, ElseBB);

        ELLVM->builder->SetInsertPoint(ThenBB);
        llvm::Value *thenValue = this->then_val->codegen(CodegenContext());
        ELLVM->builder->CreateBr(EndBB);

        ELLVM->builder->SetInsertPoint(ElseBB);
        llvm::Value *elseValue = this->else_val->codegen(CodegenContext());
        ELLVM->builder->CreateBr(EndBB);

        if (elseValue->getType() != thenValue->getType())
        {
            ELLVM->warnLog("The else value type (" + tyToStr(elseValue->getType()) + ") does not match with the expected type of '" + tyToStr(thenValue->getType()) + "'", else_val->position);
            elseValue = castTo(elseValue, thenValue->getType(), else_val->position);
        }

        ELLVM->builder->SetInsertPoint(EndBB);

        auto finalVal = ELLVM->builder->CreatePHI(thenValue->getType(), 2, "if.expr.final");
        finalVal->addIncoming(thenValue, ThenBB);
        finalVal->addIncoming(elseValue, ElseBB);

        return finalVal;
    }
} // namespace eliz
