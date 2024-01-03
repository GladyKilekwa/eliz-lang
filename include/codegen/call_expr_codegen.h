#pragma once

namespace eliz
{
    llvm::Function *getFn(expr*, std::vector<eliz::EType *>);
    llvm::Value *call_expr::codegen(CodegenConfig cfg)
    {
        llvm::Value *self_value = nullptr;

        llvm::Function *func = getFn(caller, this->generic_params);
        unsigned int i = 0;
        std::vector<llvm::Value *> args_;
        debug("Caller tag: " + std::to_string((int)caller->tag));

        if (!func)
        {
            debug("[SECTION 1] call_expr::codegen()");
        }

        debug("[DEBUG 1] '" + func->getName().str() + "' call_expr::codegen()");

        debug("[SECTION 3] call_expr::codegen()");

        if (caller->tag == stmt::MEMBER_EXPR)
        {
            if (func->arg_size() <= 0)
            {
                ELLVM->errLog("The method '" + func->getName().str() + "' did not expect a 'self' value", caller->position);
                exit(EXIT_FAILURE);
            }
            debug("[SECTION 4+1] call_expr::codegen()");
            CodegenConfig call_cfg;

            call_cfg.load = true;
            if (!func->isVarArg())
            {
                debug("[SECTION 4+2] call_expr::codegen()");
                if (func->arg_begin()->hasAttribute(llvm::Attribute::AttrKind::ByRef))
                {
                    debug("[SECTION 4+3] call_expr::codegen()");
                    debug("HAS ATTR: llvm::Attribute::AttrKind::ByRef");
                    call_cfg.load = false;
                }
            }

            debug("[SECTION 4+4] call_expr::codegen()");
            self_value = bsc::getDerivedFromBase<expr, member_expr>(caller)->object->codegen(call_cfg);
            if (!func->isVarArg())
            {
                if ((func->arg_begin() + i)->getType() != self_value->getType())
                {
                    ELLVM->warnLog("Self type (" + typeToStr(getETypeFromTy(self_value->getType())) + ") does not match with the method first argument type (" + typeToStr(getETypeFromTy(func->arg_begin()->getType())) + ")", bsc::getDerivedFromBase<expr, member_expr>(caller)->object->position);
                }
            }

            debug("[SECTION 4+5] call_expr::codegen()");
            args_.push_back(self_value);
            i++;
        }

        if (args.size() != func->arg_size() && !func->isVarArg() && caller->tag != stmt::MEMBER_EXPR)
        {
            debug("[SECTION 2] call_expr::codegen()");

            ELLVM->errLog("Expected "+ std::to_string(func->arg_size()) +" arguments for the function call '" + stmtToStr(caller) + "', but " + std::to_string(args.size()) + " " + (args.size() > 1 ? "were" : "was") + " given", position, (
                args.size() == func->arg_size()+1 ? std::optional<std::string>("Remove argument #"+std::to_string(args.size())+": "+stmtToStr(args.back())) : std::nullopt
            ));

            exit(EXIT_FAILURE);
        }

        debug("[START] Args: call");
        for (expr *arg : args)
        {
            debug("[SECTION 1] For-loop: call");
            CodegenConfig call_cfg;
            call_cfg.load = true;
            if (!func->isVarArg())
            {
                call_cfg.ty = (func->arg_begin() + i)->getType();
                if ((func->arg_begin() + i)->hasAttribute(llvm::Attribute::AttrKind::ByRef))
                {
                    debug("HAS ATTR: Dereferenceable");
                    call_cfg.load = false;
                }
            }
            llvm::Value *tValue = arg->codegen(call_cfg);
            if (tValue != nullptr)
            {
                debug("[SECTION 1.1] tValue != nullptr: call");
                if (!func->isVarArg())
                {
                    if (tValue->getType() != (func->arg_begin() + i)->getType())
                    {
                        ELLVM->warnLog("The argument #" + std::to_string((i + 1) - ((int)this->caller->tag == MEMBER_EXPR)) + " type (" + tyToStr(tValue->getType()) + ") does not match the expected type of '" + tyToStr((func->arg_begin() + i)->getType()) + "'", arg->position);
                        tValue = castTo(tValue, (func->arg_begin() + i)->getType(), arg->position);
                        if (!tValue)
                            exit(EXIT_FAILURE);
                    }
                }
                args_.push_back(tValue);
                debug("[SECTION 1.9] tValue != nullptr: call");
            }
            i++;
            debug("[SECTION 2] For-loop: call");
        }
        debug("[END] Args: call");
        std::string call_name;
        if (func->getReturnType() != ELLVM->builder->getVoidTy())
            call_name = "call.expr";

        llvm::Value *call_value = ELLVM->builder->CreateCall(func, args_, call_name.c_str());

        if (!cfg.load && call_value->getType() != ELLVM->builder->getVoidTy())
        {
            llvm::Value *temp_var = ELLVM->createEntryBBAlloca(ELLVM->currFn, "call.expr.tmp", call_value->getType());
            ELLVM->builder->CreateStore(call_value, temp_var);

            return temp_var;
        }

        return call_value;
    }
} // namespace eliz