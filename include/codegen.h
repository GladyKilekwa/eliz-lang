#pragma once
#include "ast.h"
namespace eliz
{
    llvm::Type *defaultReturnType = nullptr;
    std::string getOverloadedOp(token &Operator)
    {
        auto x = OVERLOADED_OP.find(Operator.name);
        if (x != OVERLOADED_OP.end())
            return OVERLOADED_OP[Operator.name];

        ELLVM->errLog("No overloaded operator possible for '" + Operator.value + "'", Operator.pos);
        exit(1);
        return "<no-op>";
    }

    void LogInexistingMemoryAddress(CodegenConfig cfg, expr *exp)
    {
        if (!cfg.load)
        {
            ELLVM->errLog("Inexisting memory address for expression", exp->position);
            exit(1);
        }
    }

    std::string tyToStr(llvm::Type *Ty)
    {
        eliz::debug("======= START: tyToStr() =======");

        if (!Ty)
        {
            eliz::debug("======= END(2): tyToStr() =======");
            return "<unknown-type>";
        }

        std::string begin;

        while (Ty->isPointerTy() || Ty->isArrayTy())
        {
            if (Ty->isPointerTy())
            {
                Ty = Ty->getNonOpaquePointerElementType();
                begin += "*";
            }
            else if (Ty->isArrayTy())
            {
                auto arr = bsc::getDerivedFromBase<llvm::Type, llvm::ArrayType>(Ty);
                Ty = arr->getArrayElementType();
                begin += "[" + std::to_string(arr->getArrayNumElements()) + "]";
            }
        }

        if (reverseTypeMap.count(Ty) != 0)
        {
            eliz::debug("======= END(3): tyToStr() =======");
            return begin + typeToStr(reverseTypeMap.at(Ty));
        }

        std::string type_str;

        eliz::debug("======= SECTION 1: tyToStr() =======");
        llvm::raw_string_ostream rso(type_str);
        Ty->print(rso, false, true);
        type_str = rso.str();

        eliz::debug("======= END(1): tyToStr() =======");

        return begin + type_str;
    }

    llvm::Type *getTyFromName(std::string Name, node_pos ExceptionPos = node_pos())
    {
        if (Name.empty())
            return ELLVM->builder->getVoidTy();

        llvm::Type *ret = typeMap[Name];

        if (!ret)
        {
            // Did you mean ??
            std::string closest;
            auto it = typeMap.lower_bound(Name);

            // Try to find the type
            // in lowercase
            for (const auto &[key, val] : typeMap)
            {
                if (bsc::toLower(key) == bsc::toLower(Name))
                {
                    closest = key;
                    break;
                }
            }

            if (closest.empty() && (it != typeMap.end()))
                closest = it->first;

            ELLVM->errLog("Undeclared type usage: '" + Name + "'", ExceptionPos, (closest.empty() || closest == Name ? std::nullopt : std::optional<std::string>("Did you mean: '" + closest + "' ?")));
            exit(EXIT_FAILURE);
        }

        return ret;
    }

    llvm::Type *getTyFromEType(EType *ty)
    {
        if (!ty)
        {
            ELLVM->errLog("Invalid type", ty->position);
            exit(EXIT_FAILURE);
        }

        switch (ty->tag)
        {
        case EType::ETypeTag::BASE_TYPE:
            return getTyFromName(bsc::getDerivedFromBase<EType, BaseType>(ty)->id, ty->position);
        case EType::ETypeTag::POINTER_TO:
            return getTyFromEType(bsc::getDerivedFromBase<EType, PointerTo>(ty)->pointed)->getPointerTo();
        case EType::ETypeTag::ARRAY_OF:
            if (bsc::getDerivedFromBase<EType, ArrayOf>(ty)->size >= 1)
                return llvm::ArrayType::get(
                    getTyFromEType(bsc::getDerivedFromBase<EType, ArrayOf>(ty)->elemType), bsc::getDerivedFromBase<EType, ArrayOf>(ty)->size);
            else
            {
                return (
                    getTyFromEType(bsc::getDerivedFromBase<EType, ArrayOf>(ty)->elemType)->getPointerTo());
            }
        case EType::ETypeTag::TUPLE_TYPE:
        {
            std::vector<llvm::Type *> tys;
            for (EType *t : bsc::getDerivedFromBase<EType, TupleTy>(ty)->elements)
            {
                tys.push_back(getTyFromEType(t));
            }
            return llvm::StructType::create(tys, "tuple(" + bsc::join(bsc::transformTo<llvm::Type *, std::string>(tys, tyToStr), ", ") + ")");
        }
        case EType::ETypeTag::GENERIC_TYPE:
        {
            auto t = bsc::getDerivedFromBase<EType, GenericTy>(ty);
            auto _tmp = GG->getGeneric(GenericKey(t->base->id, GenericKeyType::STRUCT_KEY), t->position);

            if (GG->isInvalidGeneric(_tmp))
            {
                ELLVM->errLog("No generic type named: '" + t->base->id + "'", t->position);
                exit(EXIT_FAILURE);
            }

            struct_decl_stmt *str = bsc::getDerivedFromBase<stmt, struct_decl_stmt>(_tmp->second.getGenericNode());

            if (t->parameters.size() < str->generic_params.size())
            {
                ELLVM->errLog("Expected " + std::to_string(str->generic_params.size()) + " type parameters for generic type, but only " + std::to_string(t->parameters.size()) + " " + (t->parameters.size() > 1 ? "were" : "was") + " given", t->position);
                exit(EXIT_FAILURE);
            }
            else if (t->parameters.size() > str->generic_params.size())
            {
                ELLVM->warnLog("Expected " + std::to_string(str->generic_params.size()) + " type parameters for generic type, but " + std::to_string(t->parameters.size()) + " were given (ignoring the rest)", t->position);
            }

            std::vector<llvm::Type *> tys = bsc::transformTo<EType *, llvm::Type *>(t->parameters, getTyFromEType);
            str->codegen(CodegenConfig().setGeneric(tys));
            std::string generic_text = t->base->id + "<" + bsc::join(bsc::transformTo<llvm::Type *, std::string>(tys, tyToStr), ", ") + ">";

            if (typeMap.find(generic_text) == typeMap.end())
            {
                ELLVM->errLog("Failed to generate concrete type from generic type", t->position);
                exit(EXIT_FAILURE);
            }

            return typeMap[generic_text];
        }
        case EType::ETypeTag::UNKNOWN_TYPE:
        default:
            ELLVM->errLog("Invalid type", ty->position);
            exit(EXIT_FAILURE);
        }
    }

    llvm::Value *castTo(llvm::Value *v, llvm::Type *ty, node_pos pos = node_pos(), std::optional<std::string> help = std::nullopt)
    {
        llvm::Type *vTy = v->getType();
        llvm::Value *res = nullptr;
        eliz::debug("======== START: castTo() ========");

        if (vTy->isIntegerTy() && ty->isIntegerTy())
        {
            eliz::debug("======== int && int: castTo() ========");
            DEBUG << "[debug] Integer sizes: " << vTy->getIntegerBitWidth() << " | " << ty->getIntegerBitWidth() << "\n";
            res = ELLVM->builder->CreateIntCast(v, ty, true, "cast.int");

            if (vTy->getIntegerBitWidth() < ty->getIntegerBitWidth())
            {
                eliz::debug("======== SExt cast: castTo() ========");

                // ELLVM->builder->CreateSExt(v, ty);
            }
            else if (vTy->getIntegerBitWidth() > ty->getIntegerBitWidth())
            {
                eliz::debug("======== Trunc cast: castTo() ========");

                // ELLVM->builder->CreateTrunc(v, ty);
            }
        }
        else if (vTy->isFloatingPointTy() && ty->isFloatingPointTy())
        {
            eliz::debug("======== fp && fp: castTo() ========");
            res = ELLVM->builder->CreateFPCast(v, ty, "cast.fp");

            if (vTy->isFloatTy() && ty->isDoubleTy())
            {
                eliz::debug("======== FPExt cast: castTo() ========");

                // ELLVM->builder->CreateFPExt(v, ty);
            }
            else if (vTy->isDoubleTy() && ty->isFloatTy())
            {
                eliz::debug("======== FPTrunc cast: castTo() ========");

                // ELLVM->builder->CreateFPTrunc(v, ty);
            }
        }
        else if (vTy->isPointerTy() && ty->isPointerTy())
        {
            eliz::debug("======== ptr && ptr: castTo() ========");

            res = ELLVM->builder->CreateBitCast(v, ty, "cast.bitcast");
        }
        else if (vTy->isIntegerTy() && ty->isFloatingPointTy())
        {
            eliz::debug("======== int && fp: castTo() ========");

            res = ELLVM->builder->CreateSIToFP(v, ty, "cast.sitofp");
        }
        else if (vTy->isFloatingPointTy() && ty->isIntegerTy())
        {
            eliz::debug("======== fp && int: castTo() ========");

            res = ELLVM->builder->CreateFPToSI(v, ty, "cast.fptosi");
        }
        else if (vTy->isPointerTy() && ty->isIntegerTy())
        {
            eliz::debug("======== ptr && int: castTo() ========");

            res = ELLVM->builder->CreatePtrToInt(v, ty, "cast.ptrtoint");
        }
        else if (vTy->isIntegerTy() && ty->isPointerTy())
        {
            eliz::debug("======== int && ptr: castTo() ========");

            res = ELLVM->builder->CreateIntToPtr(v, ty, "cast.inttoptr");
        }
        else if (vTy->isStructTy() && ty->isStructTy())
        {
            eliz::debug("======== struct && struct: castTo() ========");

            res = v;
        }

        if (vTy == ty)
        {
            eliz::debug("======== ty == ty: castTo() ========");
            res = v;
        }

        if (!res)
        {
            ELLVM->errLog("No viable conversion from '" + tyToStr(vTy) + "' to '" + tyToStr(ty) + "'", pos, help);
            exit(1);
        }

        eliz::debug("======== END: castTo() ========");

        return res;
    }

    EType *getETypeFromTy(llvm::Type *ty)
    {
        auto it = std::find_if(typeMap.begin(), typeMap.end(), [&](auto v)
                               { return v.second == ty; });

        if (it == typeMap.end())
        {
            if (reverseTypeMap.count(ty) != 0)
            {
                eliz::debug("[getETypeFromTy] Found in reverseTypeMap.count(ty) != 0");
                return reverseTypeMap.at(ty);
            }

            eliz::debug("[getETypeFromTy] Getting from LLVM");

            std::string _out;
            llvm::raw_string_ostream fd(_out);
            ty->print(fd, false, true);
            return new BaseType(fd.str());
        }

        eliz::debug("[getETypeFromTy] Returning from typeMap");
        return new BaseType(it->first);
    }

    std::string typeToStr_ETypeWithoutGeneric(EType *g)
    {
        if (g->tag == EType::GENERIC_TYPE)
        {
            return bsc::getDerivedFromBase<EType, GenericTy>(g)->base->id;
        }
        return typeToStr(g);
    }

    llvm::Function *getFn(expr *caller, std::vector<EType *> generics = {})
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
        if (caller->tag == stmt::MEMBER_EXPR)
        {
            memberObj = bsc::getDerivedFromBase<expr, member_expr>(caller)->object->codegen(CodegenConfig());
            DEBUG << "[$] " << typeToStr(getETypeFromTy(memberObj->getType())) << " (" << (int)getETypeFromTy(memberObj->getType())->tag << ")\n";
            DEBUG << "[$] " << tyToStr(memberObj->getType()) << " (" << (int)getETypeFromTy(memberObj->getType())->tag << ")\n";
        }

        gtypes = bsc::transformTo<EType *, llvm::Type *>(generics, getTyFromEType);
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
            fn->second.getGenericNode()->codegen(CodegenConfig().setGeneric(gtypes, true));                                                                                                                                                                             \
            ELLVM->currFn = old->getParent();                                                                                                                                                                                                                           \
            ELLVM->builder->SetInsertPoint(old);                                                                                                                                                                                                                        \
            ELLVM->currScope = oldS;                                                                                                                                                                                                                                    \
        }                                                                                                                                                                                                                                                               \
    }

        llvm::Function *fn = nullptr;
        switch (caller->tag)
        {
        case stmt::IDENTIFIER_EXPR:
            sym = bsc::getDerivedFromBase<expr, identifier_expr>(caller)->symbol;
            ELIZ_CODEGEN_TRY_FIND_GENERIC();
            fn = ELLVM->module->getFunction(sym + suffix);
            break;
        case stmt::SCOPE_RES_EXPR:
            sym = stmtToStr(bsc::getDerivedFromBase<expr, scope_resolution>(caller));
            ELIZ_CODEGEN_TRY_FIND_GENERIC();
            fn = ELLVM->module->getFunction(sym + suffix);
            // fn = structsMethods[getTyFromName(stmtToStr(bsc::getDerivedFromBase<expr, scope_resolution>(caller)->lhs), bsc::getDerivedFromBase<expr, scope_resolution>(caller)->lhs->position)][stmtToStr(bsc::getDerivedFromBase<expr, scope_resolution>(caller)->rhs)];
            break;
        case stmt::MEMBER_EXPR:
            eliz::debug("[1] MEMBER EXPR GETFN");
            sym = tyToStr(memberObj->getType()) + "::" + stmtToStr(bsc::getDerivedFromBase<expr, member_expr>(caller)->prop);
            ELIZ_CODEGEN_TRY_FIND_GENERIC();
            fn = ELLVM->module->getFunction(sym + suffix);
            eliz::debug("[2] MEMBER EXPR GETFN");
            break;
        default:
            eliz::debug("OTHER EXPR GETFN");
            sym = stmtToStr(caller);
            ELIZ_CODEGEN_TRY_FIND_GENERIC();
            fn = ELLVM->module->getFunction(sym + suffix);
            break;
        }

        if (!fn)
        {
            eliz::debug("UNDEFINED FN SYMBOL");
            ELLVM->errLog("Undefined function symbol: '" + sym + suffix + "'", caller->position, (includeFn.count(sym + suffix) > 0 ? std::optional<std::string>("Did you forget to import '" + includeFn.at(sym + suffix) + "' ?") : std::nullopt));

            // auto didyoumeanFn = [&](std::string search)
            // {
            //     std::map<std::string, func_def_stmt*>::iterator i = virtualFuncs.lower_bound(search);
            //     if (i != virtualFuncs.end())
            //     {
            //         const std::string key = i->first;
            //         if (key.compare(0, search.size(), search) == 0) {
            //             return i;
            //         }
            //     }
            //     return i;
            // };

            // if (didyoumeanFn(sym) != virtualFuncs.end())
            //     ELLVM->warnLog("Did you mean '" + didyoumeanFn(sym)->first + "<...>' ?", caller->position);

            exit(1);
        }
        return fn;
    }

    uint64_t getTySizeInBytes(llvm::Type *ty)
    {
        llvm::DataLayout *dl = new llvm::DataLayout(ELLVM->module);
        uint64_t ret = 0;
        ret = dl->getTypeAllocSize(ty);
        delete dl;
        return ret;
    }

    uint64_t getTySizeInBits(llvm::Type *ty)
    {
        return getTySizeInBytes(ty) * 8;
    }

    llvm::Value *program::codegen(CodegenConfig cfg)
    {
        std::vector<stmt::node_kind> UNSCOPED_NODES{
            stmt::FUNC_DEF_STMT,
            stmt::FUNC_PROTO_STMT,
            stmt::ALIAS_STMT,
            stmt::IMPORT_STMT,
            stmt::VAR_DECL_STMT,
            stmt::STRUCT_DECL_STMT,
            stmt::PROGRAM,
            stmt::NAMESPACE_DECL};

        defaultReturnType = 
            global_attr.hasTypeAttr("default_ret_type")
            ? getTyFromEType(global_attr.getTypeAttr("default_ret_type"))
            : ELLVM->builder->getVoidTy();

        for (stmt *s : body)
        {
            if (s == nullptr)
                continue;

            if (std::find(UNSCOPED_NODES.begin(), UNSCOPED_NODES.end(), s->tag) == UNSCOPED_NODES.end())
            {
                ELLVM->errLog("Statement has no storage function", s->position);
                exit(EXIT_FAILURE);
            }

            s->codegen(CodegenConfig());
        }
        return nullptr;
    }
    llvm::Value *func_proto_stmt::codegen(CodegenConfig cfg)
    {
        if (!this->generic_params.empty() && !cfg.isGeneratingGen())
        {
            eliz::debug("func_proto_stmt::codegen(): Name<generic>: " + this->symbol->toString());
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
        for (bsc::triplet<std::string, EType *, bool> p : parameters)
        {
            ty = getTyFromEType(p.second);

            if (param_tys.size() <= 0 && p.first == "self" && symbol->type == FunctionSymbolType::METHOD_IMPL_FUNC)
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

    llvm::Value *func_def_stmt::codegen(CodegenConfig cfg)
    {
        if (!this->proto->generic_params.empty() && !cfg.isGeneratingGen())
        {
            eliz::debug("func_def_stmt::codegen(): Name<generic>: " + this->proto->symbol->toString());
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
            
        eliz::debug("func_def_stmt::codegen(): Function symbol: " + function_name);

        if (!this->proto->generic_params.empty())
        {
            if (ELLVM->module->getFunction(function_name) != nullptr)
                return nullptr;
        }

        eliz::debug("[SECTION 1] func_def_stmt::codegen()");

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

        eliz::debug("[SECTION 2] func_def_stmt::codegen()");


        std::vector<llvm::Type *> param_tys;
        llvm::Type *ty = nullptr;
        for (bsc::triplet<std::string, EType *, bool> p : proto->parameters)
        {
            ty = getTyFromEType(p.second);

            if (param_tys.size() <= 0 && (p.first == "self" || p.first == "_self") && proto->symbol->type == FunctionSymbolType::METHOD_IMPL_FUNC)
            {
                if (p.second == nullptr)
                    ty = getTyFromEType(bsc::getDerivedFromBase<FunctionSymbol, MethodImplFn>(proto->symbol)->lhs->symbol);
            }

            // Check if it is a reference
            if (p.third)
                param_tys.push_back(ty->getPointerTo());
            else
                param_tys.push_back(ty);
        }

        eliz::debug("[SECTION 3] func_def_stmt::codegen()");

        if (this->proto->symbol->type == FunctionSymbolType::UNDEFINED_FUNC)
        {
            ELLVM->errLog("Invalid function symbol", this->proto->symbol->position);
            return nullptr;
        }

        eliz::debug("[SECTION 4] func_def_stmt::codegen()");


        unsigned Idx = 0;
        llvm::Function::arg_iterator AI, AE;
        bool return_stmt_encountered = false;
        bool deducted_ret_type = false;
        if (proto->symbol->type == FunctionSymbolType::STRING_FUNC)
            ELLVM->warnLog("Functions with string symbol are not recommended, because they can override Eliz's name-mangled functions", this->proto->symbol->position);

        llvm::Function *func = ELLVM->createFn(
            function_name,
            llvm::FunctionType::get(proto->ret_type != nullptr ? getTyFromEType(proto->ret_type) : defaultReturnType, param_tys, proto->variadic),
            proto->position);

        if (proto->symbol->type == FunctionSymbolType::METHOD_IMPL_FUNC)
        {
            ty = getTyFromEType(bsc::getDerivedFromBase<FunctionSymbol, MethodImplFn>(proto->symbol)->lhs->symbol);
            ELLVM->createMethod(ty, func, bsc::getDerivedFromBase<FunctionSymbol, MethodImplFn>(proto->symbol)->rhs);
        }

        eliz::debug("[SECTION 5] func_def_stmt::codegen()");


        ELLVM->currFn = func;
        Scope *sc = new Scope();
        ELLVM->currScope = sc;
        fnScopes[func] = sc;

        for (AI = func->arg_begin(), AE = func->arg_end(); AI != AE; ++AI, ++Idx)
        {
            AI->setName(proto->parameters[Idx].first);

            llvm::Value *alloca = ELLVM->createEntryBBAlloca(func, proto->parameters[Idx].first, param_tys[Idx]);
            ELLVM->builder->CreateStore(&(*AI), alloca);
            if (proto->parameters[Idx].third)
            {
                AI->addAttr(llvm::Attribute::AttrKind::ByRef);
            }

            Variable *argAsVar = new Variable(alloca, std::string(AI->getName()));
            argAsVar->setPos(this->proto->position);
            fnScopes[func]->addVar(argAsVar);
        }

        for (stmt *s : body)
        {
            if (!s)
                continue;

            if (s->tag == RETURN_STMT)
                return_stmt_encountered = true;

            if (s->tag == stmt::FUNC_DEF_STMT)
            {
                ELLVM->errLog("Nested functions in Eliz are not allowed", s->position);
                exit(EXIT_FAILURE);
            }

            s->codegen(CodegenConfig());
        }

        ELLVM->currScope->freeVars();

        eliz::debug("[SECTION 6] func_def_stmt::codegen()");


        if (!return_stmt_encountered)
        {
            if (func->getReturnType() == ELLVM->builder->getVoidTy())
            {
                ELLVM->builder->CreateRet(nullptr);
                return nullptr;
            }

            node_pos last_stmt_pos = this->proto->position;
            if (!this->body.empty())
            {
                last_stmt_pos = this->body.back()->position;
                last_stmt_pos.start = last_stmt_pos.end;
                last_stmt_pos.end += 1;
            }
            ELLVM->warnLog("Expected at least one return statement for a non-void function", last_stmt_pos);
            ELLVM->builder->CreateRet(llvm::Constant::getNullValue(func->getReturnType()));
        }
        ELLVM->currFn = nullptr;
        ELLVM->currScope = nullptr;

        if (!this->proto->generic_params.empty())
        {
            for (auto &[key, val] : overridedTypes)
            {
                typeMap[key] = val;
            }
        }

        eliz::debug("func_def_stmt::codegen(): END!");

        return nullptr;
    }
    llvm::Value *numeric_literal_expr::codegen(CodegenConfig cfg)
    {
        LogInexistingMemoryAddress(cfg, this);

        if (!is_fp)
            return llvm::ConstantInt::get(ELLVM->builder->getInt32Ty(), (uint64_t)(value));
        else
            return llvm::ConstantFP::get(ELLVM->builder->getDoubleTy(), value);
    }
    llvm::Value *return_stmt::codegen(CodegenConfig cfg)
    {
        eliz::debug("======= START: return_stmt::codegen(CodegenConfig cfg) =======");
        llvm::Value *ret_value;

        eliz::debug("======= SECTION 1: return_stmt::codegen(CodegenConfig cfg) =======");
        if (ELLVM->currFn->getReturnType() == typeMap["void"])
        {
            eliz::debug("===== FN RET TYPE VOID : RETURN VOID ======");
            if (value != nullptr)
                ELLVM->warnLog("Unnecessary return value passed for a void function", this->value->position);

            return ELLVM->builder->CreateRet(nullptr);
        }

        eliz::debug("======= SECTION 2: return_stmt::codegen(CodegenConfig cfg) =======");

        if (!value)
        {
            eliz::debug("===== FN RET VALUE NULL : GET NULLVALUE ======");
            return ELLVM->builder->CreateRet(llvm::Constant::getNullValue(ELLVM->currFn->getReturnType()));
        }

        eliz::debug("======= SECTION 3: return_stmt::codegen(CodegenConfig cfg) =======");

        ret_value = value->codegen(CodegenConfig(ELLVM->currFn->getReturnType()));

        eliz::debug("======= SECTION 4: return_stmt::codegen(CodegenConfig cfg) =======");

        if (ret_value->getType() != ELLVM->currFn->getReturnType())
        {
            eliz::debug("======= SECTION 6: return_stmt::codegen(CodegenConfig cfg) =======");
            ELLVM->warnLog("Return value type (" + tyToStr(ret_value->getType()) + ") does not match with the function return type (" + tyToStr(ELLVM->currFn->getReturnType()) + ")", position);
            eliz::debug("======= SECTION 7: return_stmt::codegen(CodegenConfig cfg) =======");
        }

        eliz::debug("======= END: return_stmt::codegen(CodegenConfig cfg) =======");

        return ELLVM->builder->CreateRet(castTo(ret_value, ELLVM->currFn->getReturnType(), this->value->position));
    }
    llvm::Value *string_literal_expr::codegen(CodegenConfig cfg)
    {
        LogInexistingMemoryAddress(cfg, this);
        return ELLVM->builder->CreateGlobalStringPtr(value, "const.str");
    }
    llvm::Value *call_expr::codegen(CodegenConfig cfg)
    {
        llvm::Value *self_value = nullptr;

        llvm::Function *func = getFn(caller, this->generic_params);
        unsigned int i = 0;
        std::vector<llvm::Value *> args_;
        eliz::debug("Caller tag: " + std::to_string((int)caller->tag));

        if (!func)
        {
            eliz::debug("[SECTION 1] call_expr::codegen()");
        }

        eliz::debug("[DEBUG 1] '" + func->getName().str() + "' call_expr::codegen()");

        eliz::debug("[SECTION 3] call_expr::codegen()");

        if (caller->tag == stmt::MEMBER_EXPR)
        {
            if (func->arg_size() <= 0)
            {
                ELLVM->errLog("The method '" + func->getName().str() + "' did not expect a 'self' value", caller->position);
                exit(EXIT_FAILURE);
            }
            eliz::debug("[SECTION 4+1] call_expr::codegen()");
            CodegenConfig call_cfg;

            call_cfg.load = true;
            if (!func->isVarArg())
            {
                eliz::debug("[SECTION 4+2] call_expr::codegen()");
                if (func->arg_begin()->hasAttribute(llvm::Attribute::AttrKind::ByRef))
                {
                    eliz::debug("[SECTION 4+3] call_expr::codegen()");
                    eliz::debug("HAS ATTR: llvm::Attribute::AttrKind::ByRef");
                    call_cfg.load = false;
                }
            }

            eliz::debug("[SECTION 4+4] call_expr::codegen()");
            self_value = bsc::getDerivedFromBase<expr, member_expr>(caller)->object->codegen(call_cfg);
            if (!func->isVarArg())
            {
                if ((func->arg_begin() + i)->getType() != self_value->getType())
                {
                    ELLVM->warnLog("Self type (" + typeToStr(getETypeFromTy(self_value->getType())) + ") does not match with the method first argument type (" + typeToStr(getETypeFromTy(func->arg_begin()->getType())) + ")", bsc::getDerivedFromBase<expr, member_expr>(caller)->object->position);
                }
            }

            eliz::debug("[SECTION 4+5] call_expr::codegen()");
            args_.push_back(self_value);
            i++;
        }

        if (args.size() != func->arg_size() && !func->isVarArg() && caller->tag != stmt::MEMBER_EXPR)
        {
            eliz::debug("[SECTION 2] call_expr::codegen()");
            ELLVM->errLog("The function '" + stmtToStr(caller) + "' parameters does not match with the call arguments", position);
            exit(1);
        }

        eliz::debug("[START] Args: call");
        for (expr *arg : args)
        {
            eliz::debug("[SECTION 1] For-loop: call");
            CodegenConfig call_cfg;
            call_cfg.load = true;
            if (!func->isVarArg())
            {
                call_cfg.ty = (func->arg_begin() + i)->getType();
                if ((func->arg_begin() + i)->hasAttribute(llvm::Attribute::AttrKind::ByRef))
                {
                    eliz::debug("HAS ATTR: Dereferenceable");
                    call_cfg.load = false;
                }
            }
            llvm::Value *tValue = arg->codegen(call_cfg);
            if (tValue != nullptr)
            {
                eliz::debug("[SECTION 1.1] tValue != nullptr: call");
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
                eliz::debug("[SECTION 1.9] tValue != nullptr: call");
            }
            i++;
            eliz::debug("[SECTION 2] For-loop: call");
        }
        eliz::debug("[END] Args: call");
        std::string call_name;
        if (func->getReturnType() != ELLVM->builder->getVoidTy())
            call_name = "call.expr";
            
        llvm::Value *call_value = ELLVM->builder->CreateCall(func, args_, call_name.c_str());

        if (!cfg.load && call_value->getType() != ELLVM->builder->getVoidTy()) {
            llvm::Value *temp_var = ELLVM->createEntryBBAlloca(ELLVM->currFn, "call.expr.tmp", call_value->getType());
            ELLVM->builder->CreateStore(call_value, temp_var);

            return temp_var;
        }

        return call_value;
    }
    llvm::Value *llvmdiv(llvm::Value *lhs, llvm::Value *rhs, node_pos position = node_pos())
    {
        rhs = castTo(rhs, ELLVM->builder->getDoubleTy(), position);
        lhs = castTo(lhs, ELLVM->builder->getDoubleTy(), position);
        if (llvm::isa<llvm::ConstantInt>(rhs))
        {
            if (llvm::dyn_cast<llvm::ConstantInt>(rhs)->isZero())
            {
                ELLVM->errLog("Attempt to divide by zero", position);
            }
        }
        else if (llvm::isa<llvm::ConstantFP>(rhs))
        {
            if (llvm::dyn_cast<llvm::ConstantFP>(rhs)->isZero())
            {
                ELLVM->errLog("Attempt to divide by zero", position);
            }
        }

        eliz::debug("[START] LLVM-DIV function ()");
        llvm::Value *zerov = llvm::ConstantFP::get(ELLVM->builder->getDoubleTy(), 0.0);
        if (!zerov)
        {
            eliz::debug("[SECTION 5] LLVM-DIV function ()");
        }

        if (!rhs || !lhs)
        {
            eliz::debug("[SECTION 6] LLVM-DIV function ()");
        }

        eliz::debug("[SECTION 3] LLVM-DIV function ()");
        llvm::Value *iszero = ELLVM->builder->CreateFCmpUEQ(
            rhs, zerov, "zerodivcheck.cond");

        eliz::debug("[SECTION 1] LLVM-DIV function ()");
        llvm::BasicBlock *ZeroBB = ELLVM->createBB("zerodivcheck.zeroexception", ELLVM->currFn);
        llvm::BasicBlock *ElseBB = ELLVM->createBB("zerodivcheck.ok", ELLVM->currFn);
        ELLVM->builder->CreateCondBr(
            iszero,
            ZeroBB,
            ElseBB);

        eliz::debug("[SECTION 2] LLVM-DIV function ()");

        ELLVM->builder->SetInsertPoint(ZeroBB);

        ELLVM->panicAbort("DivisionByZeroError: Division by zero not possible", position);

        eliz::debug("[SECTION 4] LLVM-DIV function ()");
        ELLVM->builder->CreateBr(ElseBB);
        ELLVM->builder->SetInsertPoint(ElseBB);

        eliz::debug("[END] LLVM-DIV function ()");
        return ELLVM->builder->CreateFDiv(
            lhs, rhs, "bin.div");
    }
    bool llvmisnumeric(llvm::Value *v)
    {
        if (v->getType()->isFloatingPointTy() || v->getType()->isIntegerTy())
        {
            return true;
        }

        return false;
    }
    llvm::Value *binary_expr::codegen(CodegenConfig cfg)
    {
        LogInexistingMemoryAddress(cfg, this);
        llvm::Value *left = lhs->codegen(CodegenConfig());
        llvm::Value *right = rhs->codegen(CodegenConfig());

        if (left->getType()->isStructTy())
        {
            llvm::Function *meth = nullptr;
            meth = structsMethods[left->getType()][getOverloadedOp(op)];
            if (meth != nullptr)
                return ELLVM->builder->CreateCall(meth, {left, right}, "call.overload.binary");
        }

        if (right->getType() != left->getType())
        {
            right = castTo(right, left->getType(), rhs->position, "Did you forget to implement the '" + getOverloadedOp(op) + "' method to the '" + tyToStr(left->getType()) + "' type?");
        }

        if (op.name == "PLUS")
        {
            if (left->getType()->isFloatingPointTy())
                return ELLVM->builder->CreateFAdd(left, right, "bin.add.fp");

            return ELLVM->builder->CreateAdd(left, right, "bin.add");
        }
        else if (op.name == "MINUS")
        {
            if (left->getType()->isFloatingPointTy())
                return ELLVM->builder->CreateFSub(left, right, "bin.sub.fp");

            return ELLVM->builder->CreateSub(left, right, "bin.sub");
        }

        else if (op.name == "MUL")
        {
            if (left->getType()->isFloatingPointTy())
                return ELLVM->builder->CreateFMul(left, right, "bin.mul.fp");

            return ELLVM->builder->CreateMul(left, right, "bin.mul");
        }

        else if (op.name == "DIV")
            return llvmdiv(left, right, this->position);

        else if (op.name == "MOD")
        {
            return ELLVM->builder->CreateSRem(left, right, "bin.mod");
        }

        else if (op.name == "LOW")
        {
            if (left->getType()->isFloatingPointTy())
            {
                left = ELLVM->builder->CreateFCmpOLT(
                    left,
                    right,
                    "cmp.lt.fp");
            }
            else
            {
                left = ELLVM->builder->CreateICmpSLT(left, right, "cmp.lt");
            }
        }
        else if (op.name == "SUP")
        {
            if (left->getType()->isFloatingPointTy())
            {
                left = ELLVM->builder->CreateFCmpOGT(
                    left,
                    right,
                    "cmp.gt.fp");
            }
            else
            {
                left = ELLVM->builder->CreateICmpSGT(left, right, "cmp.gt");
            }
        }
        else if (op.name == "NOT_EQ")
        {
            if (left->getType()->isFloatingPointTy())
                left = ELLVM->builder->CreateFCmpUNE(
                    left,
                    right,
                    "cmp.ne.fp");

            else
                left = ELLVM->builder->CreateICmpNE(
                    left,
                    right,
                    "cmp.ne");
        }
        else if (op.name == "DOUBLE_EQ")
        {
            if (left->getType()->isFloatingPointTy())
                left = ELLVM->builder->CreateFCmpUNE(
                    left,
                    right,
                    "cmp.eq.fp");

            else
                left = ELLVM->builder->CreateICmpEQ(
                    left,
                    right,
                    "cmp.eq");
        }
        else if (op.name == "LOW_EQ")
        {
            if (left->getType()->isFloatingPointTy())
            {
                left = ELLVM->builder->CreateFCmpOLE(
                    left,
                    right,
                    "cmp.le.fp");
            }
            else
            {
                left = ELLVM->builder->CreateICmpSLE(left, right, "cmp.le");
            }
        }
        else if (op.name == "SUP_EQ")
        {
            if (left->getType()->isFloatingPointTy())
            {
                left = ELLVM->builder->CreateFCmpOGE(
                    left,
                    right,
                    "cmp.ge.fp");
            }
            else
            {
                left = ELLVM->builder->CreateICmpSGE(left, right, "cmp.ge");
            }
        }
        else if (op.name == "AND")
        {
            // &&/and
            // left = castTo(left, ELLVM->builder->getInt1Ty());
            // right = castTo(right, ELLVM->builder->getInt1Ty());

            left = ELLVM->builder->CreateAnd(left, right, "bin.and");
        }
        else if (op.name == "OR")
        {
            // ||/or
            // left = castTo(left, ELLVM->builder->getInt1Ty());
            // right = castTo(right, ELLVM->builder->getInt1Ty());

            left = ELLVM->builder->CreateOr(left, right, "bin.or");
        }
        else if (op.name == "BW_XOR")
        {
            return ELLVM->builder->CreateXor(left, right, "bin.bw.xor");
        }
        else if (op.name == "BW_LSHIFT")
        {
            return ELLVM->builder->CreateShl(left, right, "bin.bw.shl");
        }
        else if (op.name == "BW_RSHIFT")
        {
            return ELLVM->builder->CreateAShr(left, right, "bin.bw.shr");
        }
        else
        {
            ELLVM->errLog("Unsupported binary operator: '" + op.value + "'", position);
            exit(1);
        }

        return castTo(left, ELLVM->builder->getInt1Ty(), this->position);
    }
    llvm::Value *bool_literal_expr::codegen(CodegenConfig cfg)
    {
        LogInexistingMemoryAddress(cfg, this);
        return ELLVM->builder->getInt1(value);
    }
    llvm::Value *if_stmt::codegen(CodegenConfig cfg)
    {
        llvm::Value *CondV = condition->codegen(CodegenConfig());
        if (!CondV)
            return nullptr;

        eliz::debug("The if statement debuug");
        CondV = castTo(CondV, ELLVM->builder->getInt1Ty(), condition->position);
        eliz::debug("After The if statement debuug");

        llvm::BasicBlock *ThenBB = ELLVM->createBB("if.then", ELLVM->currFn);
        llvm::BasicBlock *ElseBB = nullptr;
        if (elseBody != nullptr)
            ElseBB = ELLVM->createBB("if.else", ELLVM->currFn);
        llvm::BasicBlock *MergeBB = ELLVM->createBB("if.end", ELLVM->currFn);

        ELLVM->builder->CreateCondBr(
            CondV,
            ThenBB,
            (ElseBB != nullptr ? ElseBB : MergeBB));

        ELLVM->builder->SetInsertPoint(ThenBB);
        body->codegen(CodegenConfig().setContinueBB(cfg.continueBB).setEndBB(cfg.endBB));
        ELLVM->builder->CreateBr(MergeBB);

        if (ElseBB != nullptr)
        {
            ELLVM->builder->SetInsertPoint(ElseBB);
            elseBody->codegen(CodegenConfig().setContinueBB(cfg.continueBB).setEndBB(cfg.endBB));

            ELLVM->builder->CreateBr(MergeBB);
        }

        ELLVM->builder->SetInsertPoint(MergeBB);
        return nullptr;
    }

    llvm::Value *var_decl_stmt::codegen(CodegenConfig cfg)
    {
        eliz::debug("[START] var_decl_stmt::codegen()");
        if (!ELLVM->currFn && !this->is_global)
        {
            ELLVM->errLog("Variable declaration without scope. Try using the 'global' keyword before the declaration", position);
            exit(EXIT_FAILURE);
        }
        eliz::debug("[SECTION 0x0001] var_decl_stmt::codegen()");

        if (ELLVM->currScope != nullptr)
        {
            eliz::debug("[SECTION 0x0002] var_decl_stmt::codegen()");
            if (ELLVM->currScope->hasLocalVariable(identifier))
            {
                ELLVM->errLog("Variable name '" + identifier + "' already defined in this scope", position, "Try to change the name '" + identifier + "' to '" + identifier + "1'");
                exit(EXIT_FAILURE);
            }
        }

        eliz::debug("[SECTION 0x0003] var_decl_stmt::codegen()");

        llvm::Type *varTy = nullptr;
        llvm::Value *v = nullptr;

        if (value != nullptr)
        {
            std::vector<stmt::node_kind> CONSTANT_EXPRESSIONS{
                expr::NUMERIC_LITERAL_EXPR,
                expr::BOOL_LITERAL_EXPR,
                expr::NULL_EXPR,
                expr::SIZEOF_EXPR};

            eliz::debug("[SECTION 0x0004] var_decl_stmt::codegen()");
            v = value->codegen(CodegenConfig());
        }

        eliz::debug("[SECTION 0x0005] var_decl_stmt::codegen()");

        if (var_type != nullptr)
            varTy = getTyFromEType(var_type);
        else if (v != nullptr && !var_type)
            varTy = v->getType();
        else {
            ELLVM->warnLog("No type found for the variable '"+this->identifier+"' (defaulting to i32)", this->position);
            varTy = ELLVM->builder->getInt32Ty();
        }

        eliz::debug("[VAR_DECL] SECTION 1: " + tyToStr(varTy));

        if (varTy->isVoidTy())
        {
            ELLVM->errLog("Invalid type (void) for a variable", this->position);
            exit(EXIT_FAILURE);
        }

        eliz::debug("[SECTION 0x0006] var_decl_stmt::codegen()");

        if (is_global)
        {
            eliz::debug("START: Global Variable");

            llvm::GlobalVariable *gvar = new llvm::GlobalVariable(
                *ELLVM->module, varTy, is_constant, llvm::GlobalValue::ExternalLinkage,
                llvm::Constant::getNullValue(varTy), identifier);

            gvar->setAlignment(llvm::MaybeAlign(4));

            eliz::debug("SECTION 1: Global Variable");
            if (static_cast<llvm::Value *>(gvar) == nullptr)
            {
                eliz::debug("SECTION 2: Global variable");
            }

            if (!llvm::isa<llvm::Constant>(v))
            {
                v = llvm::Constant::getNullValue(varTy);
            }

            eliz::debug("SECTION 3: Global variable");
            globalValues[identifier] = new eliz::Variable(static_cast<llvm::Value *>(gvar), identifier, true, v, is_constant, this->position);
            eliz::debug("END: Global Variable");
            return gvar;
        }

        eliz::debug("[SECTION 0x0007] var_decl_stmt::codegen()");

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
                    llvm::Value *member = e->codegen(CodegenConfig());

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
                ELLVM->warnLog("Value type (" + tyToStr(v->getType()) + ") does not match with the variable type (" + tyToStr(varTy) + ")", position);
                v = castTo(v, varTy, value->position);
            }
        }

        if (varTy->isPointerTy() && !v)
            ELLVM->warnLog("Pointers must always be allocated or initialized, otherwise segmentation faults may occur", position);

        eliz::debug("[SECTION 1] var_decl_stmt::codegen()");

        ELLVM->currScope->addVar(new Variable(alloca, identifier, false, v, is_constant, this->position));

        eliz::debug("[SECTION 2] var_decl_stmt::codegen()");

        return alloca;
    }
    llvm::Value *identifier_expr::codegen(CodegenConfig cfg)
    {
        eliz::Variable *var = nullptr;
        var = (ELLVM->currScope->hasVar(symbol) ? ELLVM->currScope->findVar(symbol) : globalValues[symbol]);

        if (!var)
        {
            // Did you mean ??
            std::string closest;
            auto it = ELLVM->currScope->getVars().lower_bound(symbol);

            // Try to find the variable name
            // in lowercase
            for (const auto &[key, val] : ELLVM->currScope->getVars())
            {
                if (bsc::toLower(key) == bsc::toLower(symbol))
                {
                    closest = key;
                    break;
                }
            }

            if (closest.empty() && (it != ELLVM->currScope->getVars().end()))
            {
                closest = it->first;
            }

            // _____

            ELLVM->errLog("Undefined identifier symbol: '" + symbol + "'", position, (closest.empty() ? std::nullopt : std::optional<std::string>("Did you mean: '" + closest + "' ?")));
            exit(EXIT_FAILURE);
        }

        if (cfg.modifyValue && var->isConst())
        {
            ELLVM->errLog("Trying to modify the value of an immutable variable", position);
            exit(EXIT_FAILURE);
        }

        if (!cfg.load)
            return var->getPointer();

        return var->getValue();
    }
    llvm::Value *assign_expr::codegen(CodegenConfig cfg)
    {
        eliz::debug("START: assign_expr::codegen(CodegenConfig cfg)");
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

        eliz::debug("END: assign_expr::codegen(CodegenConfig cfg)");
        return toAssign;
    }
    llvm::Value *while_stmt::codegen(CodegenConfig cfg)
    {
        eliz::debug("The while statement debuug");
        llvm::BasicBlock *CondBB = ELLVM->createBB("while.cond", ELLVM->currFn);
        ELLVM->builder->CreateBr(CondBB);
        ELLVM->builder->SetInsertPoint(CondBB);
        llvm::Value *CondV = condition->codegen(CodegenConfig());
        if (!CondV)
            return nullptr;
        CondV = castTo(CondV, ELLVM->builder->getInt1Ty(), condition->position);
        eliz::debug("After The while statement debuug");

        llvm::BasicBlock *LoopBB = ELLVM->createBB("while.loop", ELLVM->currFn);
        llvm::BasicBlock *EndBB = ELLVM->createBB("while.end", ELLVM->currFn);

        ELLVM->builder->CreateCondBr(CondV, LoopBB, EndBB);
        ELLVM->builder->SetInsertPoint(LoopBB);

        body->codegen(CodegenConfig().setContinueBB(LoopBB).setEndBB(EndBB));

        ELLVM->builder->CreateBr(CondBB);
        ELLVM->builder->SetInsertPoint(EndBB);

        return nullptr;
    }
    llvm::Value *struct_decl_stmt::codegen(CodegenConfig cfg)
    {
        if (!this->generic_params.empty() && !cfg.isGeneratingGen())
        {
            if (GG->addGeneric(GenericKey(this->name, GenericKeyType::STRUCT_KEY), this->generic_params, this))
            {
                ELLVM->errLog("Already existing generic type: '" + this->name + "'", this->position);
                exit(EXIT_FAILURE);
            }
            return nullptr;
        }

        std::string finalName = name + (cfg.isGeneratingGen() ? "<" + bsc::join(bsc::transformTo<llvm::Type *, std::string>(cfg.genericParams, tyToStr), ", ") + ">" : "");

        if (typeMap.count(finalName) > 0)
        {
            if (cfg.isGeneratingGen())
                return nullptr;

            ELLVM->errLog("The name '" + finalName + "' is already in use as a type", this->position);
            exit(EXIT_FAILURE);
        }

        llvm::StructType *structure = llvm::StructType::create(*ELLVM->ctx, "struct." + finalName);
        typeMap[finalName] = structure;

        std::map<std::string, llvm::Type *> overridedTypes;
        for (uint64_t i = 0; i < generic_params.size(); i++)
        {
            if (typeMap.count(generic_params[i]) == 1)
            {
                overridedTypes[generic_params[i]] = typeMap[generic_params[i]];
            }
            typeMap[generic_params[i]] = cfg.genericParams.at(i);
        }

        std::vector<llvm::Type *> tys;
        int idx = 0;
        std::map<std::string, uint64_t> fields;
        for (std::pair<std::string, EType *> p : types)
        {
            tys.push_back(getTyFromEType(p.second));
            fields[p.first] = idx;
            idx++;
        }

        if (!this->is_opaque)
            structure->setBody(tys, false);

        structsFields[structure] = fields;

        // if (cfg.isGeneratingGen() && !this->generic_params.empty())
        // {
        //     reverseTypeMap[structure] = new GenericTy(
        //         new BaseType(this->name),
        //         bsc::transformTo<llvm::Type *, EType *>(cfg.genericParams, getETypeFromTy));
        // }
        // else
        reverseTypeMap[structure] = new BaseType(finalName);

        for (auto &t : generic_params)
        {
            typeMap.erase(t);
        }

        for (auto &[key, val] : overridedTypes)
        {
            typeMap[key] = val;
        }

        return nullptr;
    }
    llvm::Value *unary_expr::codegen(CodegenConfig cfg)
    {
        if (op.name == "BW_AND")
        {
            return rhs->codegen(CodegenConfig(false));
        }
        else if (op.name == "MUL")
        {
            llvm::Value *v = rhs->codegen(CodegenConfig());
            DEBUG << "[debug] " << tyToStr(v->getType()) << "\n";

            if (!v->getType()->isPointerTy())
            {
                ELLVM->errLog("The value is not a pointer (" + tyToStr(v->getType()) + "), therefore cannot be dereferenced", rhs->position);
                exit(EXIT_FAILURE);
            }

            // llvm::Value *nullv = castTo(llvm::ConstantInt::get(ELLVM->builder->getInt8Ty(), 0), v->getType());

            // llvm::Value *iszero = ELLVM->builder->CreateICmpEQ(
            //     v, nullv, "derefnullcheck.cond");

            // llvm::BasicBlock *ZeroBB = ELLVM->createBB("derefnullcheck.segfault", ELLVM->currFn);
            // llvm::BasicBlock *ElseBB = ELLVM->createBB("derefnullcheck.ok", ELLVM->currFn);
            // ELLVM->builder->CreateCondBr(
            //     iszero,
            //     ZeroBB,
            //     ElseBB);

            // ELLVM->builder->SetInsertPoint(ZeroBB);

            // ELLVM->panicAbort("NullPointerError: Attempt to dereference a null pointer", position);

            // ELLVM->builder->CreateBr(ElseBB);
            // ELLVM->builder->SetInsertPoint(ElseBB);

            if (!cfg.load)
                return v;

            llvm::LoadInst *res = ELLVM->builder->CreateLoad(v->getType()->getNonOpaquePointerElementType(), v, "deref");
            DEBUG << "[debug] " << tyToStr(res->getType()) << "\n";

            return res;
        }
        else if (op.name == "BANG")
        {
            llvm::Value *v = rhs->codegen(CodegenConfig());
            v = castTo(v, ELLVM->builder->getInt1Ty(), rhs->position);
            v = ELLVM->builder->CreateICmpEQ(
                v, ELLVM->builder->getInt1(0), "logical.not");
            v = castTo(v, ELLVM->builder->getInt1Ty(), this->position);
            return v;
        }
        else if (op.name == "MINUS")
        {
            llvm::Value *v = rhs->codegen(CodegenConfig());
            llvm::Value *zero = nullptr;
            if (v->getType()->isFloatingPointTy())
            {
                zero = llvm::ConstantFP::get(*ELLVM->ctx, llvm::APFloat(0.0));
                v = ELLVM->builder->CreateFSub(zero, v, "negate.fp");
            }
            else if (v->getType()->isIntegerTy())
            {
                zero = llvm::ConstantInt::get(ELLVM->builder->getInt32Ty(), llvm::APInt(32, 0, true));
                v = ELLVM->builder->CreateSub(zero, v, "negate.int");
            }

            return v;
        }
        else
        {
            ELLVM->errLog("Unsupported unary operator", op.pos);
            return rhs->codegen(CodegenConfig());
        }
    }
    llvm::Value *member_expr::codegen(CodegenConfig cfg)
    {
        llvm::Value *obj = nullptr;
        obj = object->codegen(CodegenConfig(false));

        if (!obj)
        {
            ELLVM->errLog("Could not access `" + tyToStr(obj->getType()->getNonOpaquePointerElementType()) + "` members", position);
            return nullptr;
        }

        if (structsFields.find(obj->getType()->getNonOpaquePointerElementType()) == structsFields.end())
        {
            ELLVM->errLog("The '" + tyToStr(obj->getType()->getNonOpaquePointerElementType()) + "' type has no members because it is neither a structure nor a class", this->object->position);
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
    llvm::Value *subscript_expr::codegen(CodegenConfig cfg)
    {
        eliz::debug("--------- SUBSCRIPT --------");
        llvm::Value *obj = object->codegen(CodegenConfig(false));
        llvm::Value *indice = index->codegen(CodegenConfig());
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
            eliz::debug("[subscript_expr::codegen] The subscript object is a struct! (" + tyToStr(objType) + ")");
            llvm::Function *meth = nullptr;
            meth = structsMethods[objType][std::string("SUBSCRIPT")];

            if (meth != nullptr)
            {
                eliz::debug("[subscript_expr::codegen] It has the subscript method! (" + tyToStr(objType) + ")");
                std::string _tmp;
                llvm::raw_string_ostream ro(_tmp);
                meth->print(ro);
                eliz::debug("Here is the overloaded method: \n" + ro.str() + "\n");
                if (!meth->isVarArg())
                {
                    if (!meth->arg_begin()->hasByRefAttr())
                        obj = ELLVM->builder->CreateLoad(objType, obj, "subscript.tmp.load");
                }
                eliz::debug("[subscript_expr::codegen] Okay, we're done. Now instead of GEPInst, we return a Call (" + tyToStr(objType) + ")");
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

            eliz::debug("--------- SUBSCRIPT MIDDLE ---------");
            memberPtr = ELLVM->builder->CreateGEP(obj->getType()->getNonOpaquePointerElementType(), obj, indices, "subscript.ptr");
        }

        if (!cfg.load)
            return memberPtr;

        eliz::debug("--------- SUBSCRIPT END --------");

        return ELLVM->builder->CreateLoad(memberPtr->getType()->getNonOpaquePointerElementType(), memberPtr, "subscript.load");
    }
    llvm::Value *alias_stmt::codegen(CodegenConfig cfg)
    {
        llvm::Type *ty = getTyFromEType(type);
        typeMap[identifier] = ty;
        return nullptr;
    }
    llvm::Value *import_stmt::codegen(CodegenConfig cfg)
    {
        if (FS::path(path).extension().empty())
            path += ".elz";

        if (!FS::exists(path) && FS::is_directory("import"))
            path = "import/" + path;

        std::ifstream modFile(path);
        if (!modFile.good())
        {
            ELLVM->errLog("Unable to open file path '" + path + "'", position);
            return nullptr;
        }
        std::string mod((std::istreambuf_iterator<char>(modFile)),
                        (std::istreambuf_iterator<char>()));

        OPENED_FILES[FS::path(path)] = mod;
        FS::path old_path = FS::current_path();
        FS::current_path(FS::path(path).parent_path());
        DEBUG << "----- IMPORT (" << path << ") -----\n";
        DEBUG << mod << "\n";
        DEBUG << "-----------------------------------\n";

        eliz::Lexer lex{mod, path};
        token_list lexOut;
        lex.scan(lexOut);
        eliz::Parser parser{lexOut, path};
        program *progOut;
        eliz::debug("[IMPORT STMT] progOut = parser.produce_ast();");
        progOut = parser.produce_ast();
        eliz::debug("[IMPORT STMT_end] progOut = parser.produce_ast();");
        ELLVM->compile(progOut);
        FS::current_path(old_path);
        return nullptr;
    }
    llvm::Value *block_stmt::codegen(CodegenConfig cfg)
    {
        eliz::debug("[START] block_stmt::codegen()");
        llvm::Value *v = nullptr;

        Scope *s = new Scope(ELLVM->currScope);
        ELLVM->currScope->addChildScope(s);
        ELLVM->currScope = s;

        for (stmt *s : this->body)
        {
            if (!s)
                continue;

            v = s->codegen(CodegenConfig().setContinueBB(cfg.continueBB).setEndBB(cfg.endBB));
        }

        s->freeVars();
        ELLVM->currScope = s->getParent();

        return v;
    }
    llvm::Value *sizeof_expr::codegen(CodegenConfig cfg)
    {
        if (!is_expr)
        {
            // Get the size of the type
            return ELLVM->builder->getInt64(
                getTySizeInBytes(
                    getTyFromEType(std::get<EType *>(this->value))));
        }

        // Get the size of the type of the expression
        return ELLVM->builder->getInt64(
            getTySizeInBytes(
                (std::get<expr *>(this->value))->codegen(CodegenConfig())->getType()));
    }

    llvm::Value *struct_literal_expr::codegen(CodegenConfig cfg)
    {
        llvm::Type *ty = getTyFromEType(this->struct_type);
        if (ty->isStructTy())
        {
            if (bsc::getDerivedFromBase<llvm::Type, llvm::StructType>(ty)->getNumElements() < fields.size())
            {
                ELLVM->errLog("More fields than expected in the structure literal", this->position);
                exit(EXIT_FAILURE);
            }
        }
        llvm::AllocaInst *var = nullptr;
        uint64_t counter = 0;
        eliz::debug("[START] llvm::Value *struct_literal_expr::codegen() -> count: " + std::to_string(fields.size()));

        if (!ty->isStructTy())
        {
            if (this->fields.empty())
            {
                ELLVM->errLog("Expected a value because the literal type is not a structure, therefore it is considered a cast", this->position);
                exit(EXIT_FAILURE);
            }

            return castTo(this->fields.begin()->second->codegen(CodegenConfig()), ty, this->position);
        }
        else
        {
            var = ELLVM->createEntryBBAlloca(ELLVM->currFn, "struct.literal", ty);
            for (auto const &p : this->fields)
            {
                uint64_t fieldIdx = counter;
                if (!this->is_unnamed && !ty->isArrayTy())
                {
                    if (structsFields.find(ty) != structsFields.end())
                    {
                        if (structsFields.at(ty).find(p.first) != structsFields.at(ty).end())
                            fieldIdx = structsFields.at(ty).at(p.first);

                        else
                        {
                            ELLVM->errLog("The field '" + p.first + "' is not a valid field", this->position);
                        }
                    }
                    else
                    {
                        ELLVM->errLog("The type '" + tyToStr(ty) + "' does not have any fields", this->position);
                        exit(1);
                    }
                }

                llvm::Value *fieldPtr = ELLVM->builder->CreateGEP(ty, var, {ELLVM->builder->getInt32(0), ELLVM->builder->getInt32(fieldIdx)}, "struct.literal.access." + std::to_string(fieldIdx));
                llvm::Value *fieldVal = p.second->codegen(CodegenConfig(bsc::getDerivedFromBase<llvm::Type, llvm::StructType>(ty)->getTypeAtIndex(fieldIdx)));
                if (!fieldVal)
                {
                    ELLVM->errLog("Bad value for struct literal", p.second->position);
                    exit(EXIT_FAILURE);
                }

                if (fieldVal->getType() != bsc::getDerivedFromBase<llvm::Type, llvm::StructType>(ty)->getTypeAtIndex(fieldIdx))
                {
                    ELLVM->warnLog("Value type (" + tyToStr(fieldVal->getType()) + ") does not match with field type (" + tyToStr(bsc::getDerivedFromBase<llvm::Type, llvm::StructType>(ty)->getTypeAtIndex(fieldIdx)) + ")", p.second->position);
                }

                fieldVal = castTo(fieldVal, bsc::getDerivedFromBase<llvm::Type, llvm::StructType>(ty)->getTypeAtIndex(fieldIdx), p.second->position);
                ELLVM->builder->CreateStore(fieldVal, fieldPtr);
                counter++;
            }
        }

        if (!cfg.load)
            return var;

        return ELLVM->builder->CreateLoad(ty, var, "struct.literal.load");
    }

    llvm::Value *namespace_decl::codegen(CodegenConfig cfg)
    {
        CodegenConfig config;
        config.namespaceID = this->name->symbol;

        for (auto s : this->body)
        {
            s->codegen(config);
        }

        return nullptr;
    }

    llvm::Value *null_expr::codegen(CodegenConfig cfg)
    {
        if (!cfg.ty)
        {
            return ELLVM->builder->getInt32((uint32_t)0);
        }

        return llvm::Constant::getNullValue(cfg.ty);
    }

    llvm::Value *char_expr::codegen(CodegenConfig cfg)
    {
        LogInexistingMemoryAddress(cfg, this);
        return ELLVM->builder->getInt8(this->value);
    }

    llvm::Value *continue_stmt::codegen(CodegenConfig cfg)
    {
        if (!cfg.continueBB)
        {
            ELLVM->errLog("'continue' cannot be used here", this->position);
            exit(EXIT_FAILURE);
        }
        ELLVM->builder->CreateBr(cfg.continueBB);
        return nullptr;
    }

    llvm::Value *break_stmt::codegen(CodegenConfig cfg)
    {
        if (!cfg.endBB)
        {
            ELLVM->errLog("'break' cannot be used here", this->position);
            exit(EXIT_FAILURE);
        }
        ELLVM->builder->CreateBr(cfg.endBB);
        return nullptr;
    }

    llvm::Value *if_expr::codegen(CodegenConfig cfg)
    {
        llvm::Value *condition = this->cond->codegen(CodegenConfig());
        llvm::Value *thenValue = this->then_val->codegen(CodegenConfig());
        llvm::Value *elseValue = this->else_val->codegen(CodegenConfig());

        if (elseValue->getType() != thenValue->getType())
        {
            ELLVM->warnLog("The else value type (" + tyToStr(elseValue->getType()) + ") does not match with the expected type of '" + tyToStr(thenValue->getType()) + "'", else_val->position);
            elseValue = castTo(elseValue, thenValue->getType(), else_val->position);
        }

        auto ThenBB = ELLVM->createBB("if.expr.then", ELLVM->currFn);
        auto ElseBB = ELLVM->createBB("if.expr.else", ELLVM->currFn);
        auto EndBB = ELLVM->createBB("if.expr.end", ELLVM->currFn);
        ELLVM->builder->CreateCondBr(condition, ThenBB, ElseBB);

        ELLVM->builder->SetInsertPoint(ThenBB);
        ELLVM->builder->CreateBr(EndBB);

        ELLVM->builder->SetInsertPoint(ElseBB);
        ELLVM->builder->CreateBr(EndBB);

        ELLVM->builder->SetInsertPoint(EndBB);
        auto finalVal = ELLVM->builder->CreatePHI(thenValue->getType(), 2, "if.expr.final");
        finalVal->addIncoming(thenValue, ThenBB);
        finalVal->addIncoming(elseValue, ElseBB);

        return finalVal;
    }
}