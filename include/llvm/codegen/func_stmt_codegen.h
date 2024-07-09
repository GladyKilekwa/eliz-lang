#pragma once

namespace eliz
{
    llvm::Value *ast::FuncProtoStmt::codegen(CodegenContext cfg)
    {
        if (!this->generic_params.empty() && !cfg.isGeneratingGen())
        {
            debug("FuncProtoStmt::codegen(): Name<generic>: " + this->symbol->toString());
            GG->addGeneric(GenericKey{
                               this->symbol->toString(), GenericKeyType::FUNCTION_KEY},
                           this->generic_params, this);
            return nullptr;
        }

        std::string function_name;

        if (attr.getBoolAttr("entry") == true)
            function_name = "main";
        else
            function_name = symbol->toString() + (this->generic_params.empty() ? "" : "<" + (bsc::join(bsc::transformTo<llvm::Type *, std::string>(cfg.genericParams, tyToStr), ", ")) + ">");

        if (!this->generic_params.empty())
        {
            if (ELLVM->module->getFunction(function_name) != nullptr)
                return nullptr;
        }

        if (!this->generic_params.empty())
        {
            for (uint64_t i = 0; i < cfg.genericParams.size(); i++)
            {
                typeMap[this->generic_params.at(i)] = cfg.genericParams.at(i);
            }
        }
        std::vector<llvm::Type *> param_tys;
        llvm::Type *ty = nullptr;
        for (auto p : parameters)
        {
            if (p.second == nullptr)
            {
                if (param_tys.size() <= 0 && (p.first->symbol == "self" || p.first->symbol == "_self") && symbol->type == FunctionSymbolType::METHOD_IMPL_FUNC)
                {
                    ty = getTyFromEType(bsc::getDerivedFromBase<FunctionSymbol, MethodImplFn>(symbol)->lhs->symbol);
                }
                else
                {
                    ELLVM->warnLog("No type specified for the parameter '" + p.first->symbol + "'; defaulting to i32", p.first->position);
                    ty = ELLVM->builder->getInt32Ty();
                }
            }
            else
            {
                ty = getTyFromEType(p.second);
            }

            if (ty->isVoidTy())
            {
                ELLVM->errLog("Invalid type (void) for the parameter", p.first->position);
                exit(EXIT_FAILURE);
            }

            if (param_tys.size() <= 0 && (p.first->symbol == "self" || p.first->symbol == "_self") && symbol->type == FunctionSymbolType::METHOD_IMPL_FUNC)
            {
                if (p.second == nullptr)
                    ty = getTyFromEType(bsc::getDerivedFromBase<FunctionSymbol, MethodImplFn>(symbol)->lhs->symbol);
            }

            if (p.third)
                param_tys.push_back(ty->getPointerTo());
            else
                param_tys.push_back(ty);
        }

        if (this->symbol->type == FunctionSymbolType::UNDEFINED_FUNC)
        {
            ELLVM->errLog("Invalid function symbol", this->symbol->position);
            return nullptr;
        }

        unsigned Idx = 0;
        llvm::Function *func = ELLVM->createFnProto(
            function_name,
            llvm::FunctionType::get(ret_type != nullptr ? getTyFromEType(ret_type) : defaultReturnType, param_tys, variadic));

        if (symbol->type == FunctionSymbolType::METHOD_IMPL_FUNC)
        {
            ty = getTyFromEType(bsc::getDerivedFromBase<FunctionSymbol, MethodImplFn>(symbol)->lhs->symbol);
            ELLVM->createMethod(ty, func, bsc::getDerivedFromBase<FunctionSymbol, MethodImplFn>(symbol)->rhs);
        }

        return nullptr;
    }

    llvm::Value *ast::FuncDefStmt::codegen(CodegenContext cfg)
    {
        if (!this->proto->generic_params.empty() && !cfg.isGeneratingGen())
        {
            debug("FuncDefStmt::codegen(): Name<generic>: " + this->proto->symbol->toString());
            GG->addGeneric(GenericKey{
                               this->proto->symbol->toString(), GenericKeyType::FUNCTION_KEY},
                           this->proto->generic_params, this);
            return nullptr;
        }

        std::string function_name;

        if (attr.getBoolAttr("entry") == true)
            function_name = "main";
        else
            function_name = proto->symbol->toString() + (this->proto->generic_params.empty() ? "" : "<" + (bsc::join(bsc::transformTo<llvm::Type *, std::string>(cfg.genericParams, tyToStr), ", ")) + ">");

        debug("FuncDefStmt::codegen(): Function symbol: " + function_name);

        if (!this->proto->generic_params.empty())
        {
            if (ELLVM->module->getFunction(function_name) != nullptr)
                return nullptr;
        }

        debug("[SECTION 1] FuncDefStmt::codegen()");

        std::map<std::string, llvm::Type *> overridedTypes;
        if (!this->proto->generic_params.empty())
        {
            for (uint64_t i = 0; i < cfg.genericParams.size(); i++)
            {
                if (typeMap.count(this->proto->generic_params.at(i)) == 1)
                {
                    overridedTypes[this->proto->generic_params.at(i)] = typeMap[this->proto->generic_params.at(i)];
                }
                typeMap[this->proto->generic_params.at(i)] = cfg.genericParams.at(i);
            }
        }

        debug("[SECTION 2] FuncDefStmt::codegen()");

        std::vector<llvm::Type *> param_tys;
        llvm::Type *ty = nullptr;
        for (auto p : proto->parameters)
        {
            if (p.second == nullptr)
            {
                if (param_tys.size() <= 0 && (p.first->symbol == "self" || p.first->symbol == "_self") && proto->symbol->type == FunctionSymbolType::METHOD_IMPL_FUNC)
                {
                    ty = getTyFromEType(bsc::getDerivedFromBase<FunctionSymbol, MethodImplFn>(proto->symbol)->lhs->symbol);
                }
                else
                {
                    ELLVM->warnLog("No type specified for the parameter '" + p.first->symbol + "'; defaulting to i32", p.first->position);
                    ty = ELLVM->builder->getInt32Ty();
                }
            }
            else
            {
                ty = getTyFromEType(p.second);
            }

            if (ty->isVoidTy())
            {
                ELLVM->errLog("Invalid type (void) for the parameter", p.second->position);
                exit(EXIT_FAILURE);
            }

            // Check if it is a reference
            if (p.third)
                param_tys.push_back(ty->getPointerTo());
            else
                param_tys.push_back(ty);
        }

        debug("[SECTION 3] FuncDefStmt::codegen()");

        if (this->proto->symbol->type == FunctionSymbolType::UNDEFINED_FUNC)
        {
            ELLVM->errLog("Invalid function symbol", this->proto->symbol->position);
            return nullptr;
        }

        debug("[SECTION 4] FuncDefStmt::codegen()");

        unsigned Idx = 0;
        llvm::Function::arg_iterator AI, AE;
        bool return_stmt_encountered = false;
        bool deducted_ret_type = false;

        llvm::Function *func = ELLVM->createFn(
            function_name,
            llvm::FunctionType::get(proto->ret_type != nullptr ? getTyFromEType(proto->ret_type) : defaultReturnType, param_tys, proto->variadic),
            proto->position);

        if (proto->symbol->type == FunctionSymbolType::METHOD_IMPL_FUNC)
        {
            debug("[FuncDefStmt::codegen()] It is a method! Let's add it!");
            ty = getTyFromEType(bsc::getDerivedFromBase<FunctionSymbol, MethodImplFn>(proto->symbol)->lhs->symbol);
            debug("[FuncDefStmt::codegen()] The type of the object method is: " + typeToStr(bsc::getDerivedFromBase<FunctionSymbol, MethodImplFn>(proto->symbol)->lhs->symbol));
            debug("[FuncDefStmt::codegen()] Was the type found? " + (ty != nullptr ? STR "true" : STR "false"));
            auto _tmp1 = ELLVM->createMethod(ty, func, bsc::getDerivedFromBase<FunctionSymbol, MethodImplFn>(proto->symbol)->rhs);
            debug("[FuncDefStmt::codegen()] The method is: " + bsc::getDerivedFromBase<FunctionSymbol, MethodImplFn>(proto->symbol)->rhs);
            auto _tmp2 = structsMethods[getTyFromEType(bsc::getDerivedFromBase<FunctionSymbol, MethodImplFn>(proto->symbol)->lhs->symbol)][bsc::getDerivedFromBase<FunctionSymbol, MethodImplFn>(proto->symbol)->rhs];
            std::stringstream ss;
            ss << (void *)_tmp1 << " == " << (void *)_tmp2;
            debug("[FuncDefStmt::codegen()] " + ss.str());
        }

        debug("[SECTION 5] FuncDefStmt::codegen()");

        ELLVM->currFn = func;
        Scope *sc = new Scope();
        ELLVM->currScope = sc;
        fnScopes[func] = sc;

        for (AI = func->arg_begin(), AE = func->arg_end(); AI != AE; ++AI, ++Idx)
        {
            AI->setName(proto->parameters[Idx].first->symbol);

            llvm::Value *alloca = ELLVM->createEntryBBAlloca(func, proto->parameters[Idx].first->symbol, param_tys[Idx]);
            ELLVM->builder->CreateStore(AI, alloca);
            if (proto->parameters[Idx].third)
            {
                AI->addAttr(llvm::Attribute::AttrKind::ByRef);
            }

            Variable *argAsVar = new Variable(alloca, std::string(AI->getName()));
            argAsVar->setPos(proto->parameters[Idx].first->position);
            fnScopes[func]->addVar(argAsVar);
        }

        for (Stmt *s : body)
        {
            if (!s)
                continue;

            if (s->tag == RETURN_STMT)
                return_stmt_encountered = true;

            if (s->tag == Stmt::FUNC_DEF_STMT)
            {
                ELLVM->errLog("Nested functions are not permitted in Eliz", s->position);
                exit(EXIT_FAILURE);
            }

            s->codegen(CodegenContext());
        }

        ELLVM->currScope->freeVars();

        debug("[SECTION 6] FuncDefStmt::codegen()");

        if (!return_stmt_encountered)
        {
            if (func->getReturnType()->isVoidTy())
            {
                debug("[SECTION 6.25] FuncDefStmt::codegen()");

                ELLVM->builder->CreateRetVoid();

                debug("[SECTION 6.499] FuncDefStmt::codegen()");

                return nullptr;
            }

            debug("[SECTION 6.5] FuncDefStmt::codegen()");

            ELLVM->warnLog("Expected at least one return statement for a non-void function",
            (
                this->end_pos
            ),
            (
                "return ...;"
            )
            );
            ELLVM->builder->CreateRet(llvm::Constant::getNullValue(func->getReturnType()));
        }

        debug("[SECTION 7] FuncDefStmt::codegen()");

        ELLVM->currFn = nullptr;
        ELLVM->currScope = nullptr;

        if (!this->proto->generic_params.empty())
        {
            for (auto &[key, val] : overridedTypes)
            {
                typeMap[key] = val;
            }
        }

        debug("FuncDefStmt::codegen(): END!");

        return nullptr;
    }

    llvm::Function *getFn(ast::Expr *caller, std::vector<ast::EType *> generics = {})
    {
        std::map<std::string, std::string> includeFn{
            {"Println", "ESL/IO"},
            {"Printf", "ESL/IO"},
            {"Prints", "ESL/IO"},
            {"memcpy", "ESL/Memory"}};
        std::string sym;
        std::string suffix;
        std::vector<llvm::Type *> gtypes;
        llvm::Value *memberObj = nullptr;
        if (caller->tag == ast::Stmt::MEMBER_EXPR)
        {
            memberObj = bsc::getDerivedFromBase<ast::Expr, ast::MemberExpr>(caller)->object->codegen(ast::CodegenContext());
            DEBUG << "[$] " << typeToStr(getETypeFromTy(memberObj->getType())) << " (" << (int)getETypeFromTy(memberObj->getType())->tag << ")\n";
            DEBUG << "[$] " << tyToStr(memberObj->getType()) << " (" << (int)getETypeFromTy(memberObj->getType())->tag << ")\n";
        }

        gtypes = bsc::transformTo<ast::EType *, llvm::Type *>(generics, getTyFromEType);
        suffix = (gtypes.empty() ? "" : "<" + bsc::join(bsc::transformTo<llvm::Type *, std::string>(gtypes, tyToStr), ", ") + ">");

#define ELIZ_CODEGEN_TRY_FIND_GENERIC()                                                                                                                                                                                                                                 \
    {                                                                                                                                                                                                                                                                   \
        auto fn = GG->getGeneric(GenericKey{sym, GenericKeyType::FUNCTION_KEY}, caller->position);                                                                                                                                                                      \
        llvm::BasicBlock *old = ELLVM->builder->GetInsertBlock();                                                                                                                                                                                                       \
        Scope *oldS = ELLVM->currScope;                                                                                                                                                                                                                                 \
        if (!GG->isInvalidGeneric(fn))                                                                                                                                                                                                                                  \
        {                                                                                                                                                                                                                                                               \
            if (generics.size() < fn->second.getGenericArgs().size())                                                                                                                                                                                                   \
            {                                                                                                                                                                                                                                                           \
                ELLVM->errLog("Expected " + std::to_string(fn->second.getGenericArgs().size()) + " type parameters for the generic function, but only " + std::to_string(generics.size()) + " " + (generics.size() > 1 ? "were" : "was") + " given", caller->position); \
                exit(EXIT_FAILURE);                                                                                                                                                                                                                                     \
            }                                                                                                                                                                                                                                                           \
            else if (generics.size() > fn->second.getGenericArgs().size())                                                                                                                                                                                              \
            {                                                                                                                                                                                                                                                           \
                ELLVM->warnLog("Expected " + std::to_string(fn->second.getGenericArgs().size()) + " type parameters for the generic function, but " + std::to_string(generics.size()) + " were given (ignoring the rest)", caller->position);                           \
            }                                                                                                                                                                                                                                                           \
            fn->second.getGenericNode()->codegen(ast::CodegenContext().setGeneric(gtypes, true));                                                                                                                                                                             \
            ELLVM->currFn = old->getParent();                                                                                                                                                                                                                           \
            ELLVM->builder->SetInsertPoint(old);                                                                                                                                                                                                                        \
            ELLVM->currScope = oldS;                                                                                                                                                                                                                                    \
        }                                                                                                                                                                                                                                                               \
    }

        llvm::Function *fn = nullptr;
        switch (caller->tag)
        {
        case ast::Stmt::IDENTIFIER_EXPR:
            sym = bsc::getDerivedFromBase<ast::Expr, ast::IdentifierExpr>(caller)->symbol;
            ELIZ_CODEGEN_TRY_FIND_GENERIC();
            fn = ELLVM->module->getFunction(sym + suffix);
            break;
        case ast::Stmt::SCOPE_RES_EXPR:
            sym = stmtToStr(bsc::getDerivedFromBase<ast::Expr, ast::ScopeResolutionExpr>(caller));
            ELIZ_CODEGEN_TRY_FIND_GENERIC();
            fn = ELLVM->module->getFunction(sym + suffix);
            // fn = structsMethods[getTyFromName(stmtToStr(bsc::getDerivedFromBase<Expr, ScopeResolutionExpr>(caller)->lhs), bsc::getDerivedFromBase<Expr, ScopeResolutionExpr>(caller)->lhs->position)][stmtToStr(bsc::getDerivedFromBase<Expr, ScopeResolutionExpr>(caller)->rhs)];
            break;
        case ast::Stmt::MEMBER_EXPR:
            debug("[1] MEMBER EXPR GETFN");
            sym = tyToStr(memberObj->getType()) + "::" + stmtToStr(bsc::getDerivedFromBase<ast::Expr, ast::MemberExpr>(caller)->prop);
            ELIZ_CODEGEN_TRY_FIND_GENERIC();
            fn = ELLVM->module->getFunction(sym + suffix);
            debug("[2] MEMBER EXPR GETFN");
            break;
        default:
            debug("OTHER EXPR GETFN");
            sym = stmtToStr(caller);
            ELIZ_CODEGEN_TRY_FIND_GENERIC();
            fn = ELLVM->module->getFunction(sym + suffix);
            break;
        }

        if (!fn)
        {
            debug("UNDEFINED FN SYMBOL");

            // Did you mean ??
            std::string closest;

            // Try to find the variable name
            // in lowercase
            for (auto fnIt = ELLVM->module->getFunctionList().begin(); fnIt != ELLVM->module->getFunctionList().end(); fnIt++)
            {
                if (bsc::toLower(fnIt->getName().str()) == bsc::toLower(sym))
                {
                    closest = fnIt->getName();
                    break;
                }
            }

            // _____
            ELLVM->errLog("Undefined function symbol: '" + sym + suffix + "'", caller->position, (includeFn.count(sym + suffix) > 0 ? std::optional<std::string>("Did you forget to import '" + includeFn.at(sym + suffix) + "' ?") : (closest.empty() ? std::nullopt : std::optional<std::string>("Did you mean: '" + closest + "' ?"))));

            exit(EXIT_FAILURE);
        }
        return fn;
    }
} // namespace eliz
