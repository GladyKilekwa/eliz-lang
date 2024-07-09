#pragma once

namespace eliz
{
    llvm::Value *ast::IfExpr::codegen(CodegenContext cfg)
    {
        llvm::Value *condition = this->cond->codegen(CodegenContext());

        auto ThenBB = ELLVM->createBB("if.Expr.then", ELLVM->currFn);
        auto ElseBB = ELLVM->createBB("if.Expr.else", ELLVM->currFn);
        auto EndBB = ELLVM->createBB("if.Expr.end", ELLVM->currFn);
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

        auto finalVal = ELLVM->builder->CreatePHI(thenValue->getType(), 2, "if.Expr.final");
        finalVal->addIncoming(thenValue, ThenBB);
        finalVal->addIncoming(elseValue, ElseBB);

        return finalVal;
    }
} // namespace eliz
