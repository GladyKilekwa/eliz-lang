#pragma once
#include "ast.h"
namespace eliz
{
    std::map<std::string, std::string> OVERLOADED_OP{
        {"PLUS", "__add__"},
        {"MINUS", "__sub__"},
        {"MUL", "__mul__"},
        {"LOW", "__lt__"},
        {"SUP", "__gt__"},
        {"NOT_EQ", "__ne__"},
        {"DOUBLE_EQ", "__eq__"},
        {"LOW_EQ", "__le__"},
        {"SUP_EQ", "__ge__"},
        {"DESTROY", "__destroy__"},
        {"CAST", "__cast__"}};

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
        std::string type_str;

        if (!Ty)
        {
            return "<unknown-type>";
        }

        eliz::debug("======= SECTION 1: tyToStr() =======");
        llvm::raw_string_ostream rso(type_str);
        Ty->print(rso);
        type_str = rso.str();

        eliz::debug("======= END: tyToStr() =======");

        return type_str;
    }

    llvm::Type *getTyFromName(std::string Name, node_pos ExceptionPos = node_pos({0, 0, std::string("<FILE>")}))
    {
        if (Name.empty() || Name == "")
            return ELLVM->builder->getVoidTy();

        llvm::Type *ret = typeMap[Name];
        if (!ret)
        {
            ELLVM->errLog("Undeclared type usage: '" + Name + "'", ExceptionPos);
            exit(EXIT_FAILURE);
        }

        return ret;
    }

    llvm::Type *getTyFromEType(EType *ty)
    {
        if (!ty)
            return ELLVM->builder->getInt32Ty();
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
            return llvm::StructType::create(tys, "tuple.struct");
        }
        case EType::ETypeTag::GENERIC_TYPE:
        {
            auto t = bsc::getDerivedFromBase<EType, GenericTy>(ty);
            if (virtualTypes.find(t->base->id) == virtualTypes.end())
            {
                ELLVM->errLog("Undeclared generic type named: '" + t->base->id + "'", t->position);
                exit(EXIT_FAILURE);
            }
            struct_decl_stmt *str = virtualTypes[t->base->id];

            // if (typeMap.count(str->generic_params[0]) > 0) {
            //     ELLVM->errLog("Existing type used as a generic parameter", str->position);
            //     exit(EXIT_FAILURE);
            // }

            typeMap[str->generic_params[0]] = getTyFromEType(t->parameters[0]);

            std::vector<llvm::Type *> tys;
            int idx = 0;
            std::map<std::string, uint64_t> fields;
            for (std::pair<std::string, EType *> p : str->types)
            {
                tys.push_back(getTyFromEType(p.second));
                fields[p.first] = idx;
                idx++;
            }
            auto final_ty = llvm::StructType::create(*ELLVM->ctx, tys, "struct." + t->base->id + "<" + tyToStr(getTyFromEType(t->parameters[0])) + ">");
            structsFields[final_ty] = fields;
            typeMap[t->base->id] = final_ty;
            return final_ty;
        }
        case EType::ETypeTag::UNKNOWN_TYPE:
            return ELLVM->builder->getInt32Ty();
        default:
            return ELLVM->builder->getInt32Ty();
        }
    }

    llvm::Value *castTo(llvm::Value *v, llvm::Type *ty)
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
            ELLVM->errLog("No viable conversion from '" + tyToStr(vTy) + "' to '" + tyToStr(ty) + "'", node_pos({0, 0, "<FILE>"}));
            exit(1);
        }

        eliz::debug("======== END: castTo() ========");

        return res;
    }

    llvm::Function *getFn(expr *caller, std::vector<EType *> generics)
    {
        std::string sym;
        std::string suffix;
        std::vector<llvm::Type *> gtypes = bsc::transformTo<EType *, llvm::Type *>(generics, getTyFromEType);
        suffix = (generics.empty() ? "" : "<" + bsc::join(bsc::transformTo<llvm::Type *, std::string>(gtypes, tyToStr), ", ") + ">");

#define ELIZ_CODEGEN_TRY_FIND_GENERIC()                                            \
    if (virtualFuncs.count(sym) > 0)                                               \
    {                                                                              \
        llvm::BasicBlock *old = ELLVM->builder->GetInsertBlock();                  \
        virtualFuncs[sym]->codegen(CodegenConfig(true, nullptr, nullptr, gtypes)); \
        ELLVM->currFn = old->getParent();                                          \
        ELLVM->builder->SetInsertPoint(old);                                       \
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
            eliz::debug("MEMBER EXPR GETFN");
            sym = tyToStr((bsc::getDerivedFromBase<expr, member_expr>(caller)->object)->codegen(CodegenConfig())->getType()) + "::" + stmtToStr(bsc::getDerivedFromBase<expr, member_expr>(caller)->prop);
            DEBUG << "[debug] SYMBOL: " << sym + suffix << "\n";
            fn = structsMethods[(bsc::getDerivedFromBase<expr, member_expr>(caller)->object)->codegen(CodegenConfig())->getType()][stmtToStr(bsc::getDerivedFromBase<expr, member_expr>(caller)->prop)];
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
            ELLVM->errLog("Undefined function symbol: '" + sym + suffix + "'", caller->position);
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
            stmt::PROGRAM};

        for (stmt *s : body)
        {
            if (s == nullptr)
                continue;

            if (std::find(UNSCOPED_NODES.begin(), UNSCOPED_NODES.end(), s->tag) == UNSCOPED_NODES.end())
            {
                ELLVM->errLog("Statement has no storage function", s->position);
                exit(1);
            }
            s->codegen(CodegenConfig());
        }
        return nullptr;
    }
    llvm::Value *func_proto_stmt::codegen(CodegenConfig cfg)
    {
        std::vector<llvm::Type *> param_tys;
        llvm::Type *ty = nullptr;
        for (bsc::triplet<std::string, EType *, bool> p : parameters)
        {
            ty = getTyFromEType(p.second);

            if (param_tys.size() <= 0 && p.first == "self" && symbol->tag == stmt::node_kind::SCOPE_RES_EXPR)
            {
                ty = (getTyFromName(stmtToStr(bsc::getDerivedFromBase<expr, scope_resolution>(symbol)->lhs), bsc::getDerivedFromBase<expr, scope_resolution>(symbol)->lhs->position));
                if (p.second != nullptr)
                    ELLVM->warnLog("The 'self' special identifier has always the type of the method type", node_pos({0, 0, "<FILE>"}));
            }

            if (p.third)
                ty = ty->getPointerTo();
            param_tys.push_back(ty);
        }

        if (this->symbol->tag != stmt::STRING_LITERAL_EXPR && this->symbol->tag != stmt::IDENTIFIER_EXPR && this->symbol->tag != stmt::SCOPE_RES_EXPR)
        {
            ELLVM->errLog("Invalid function symbol", this->symbol->position);
            return nullptr;
        }
        unsigned Idx = 0;
        llvm::Function::arg_iterator AI, AE;
        llvm::Function *func = ELLVM->createFnProto(
            stmtToStr(symbol),
            llvm::FunctionType::get(getTyFromEType(ret_type), param_tys, variadic));

        if (symbol->tag == stmt::node_kind::SCOPE_RES_EXPR)
        {
            llvm::Type *ty = getTyFromName(stmtToStr(bsc::getDerivedFromBase<expr, scope_resolution>(symbol)->lhs));
            ELLVM->createMethod(ty, func, stmtToStr(bsc::getDerivedFromBase<expr, scope_resolution>(symbol)->rhs));
        }

        return nullptr;
    }

    llvm::Value *func_def_stmt::codegen(CodegenConfig cfg)
    {
        std::string function_name = stmtToStr(proto->symbol) + (this->proto->generic_params.empty() ? "" : "<" + (bsc::join(bsc::transformTo<llvm::Type *, std::string>(cfg.genericParams, tyToStr), ", ")) + ">");
        if (cfg.genericParams.empty() && !this->proto->generic_params.empty())
        {
            virtualFuncs[stmtToStr(proto->symbol)] = this;
            return nullptr;
        }

        if (!this->proto->generic_params.empty())
        {
            for (uint64_t i = 0; i < cfg.genericParams.size(); i++)
            {
                typeMap[this->proto->generic_params.at(i)] = cfg.genericParams.at(i);
            }
        }

        std::vector<llvm::Type *> param_tys;
        llvm::Type *ty = nullptr;
        for (bsc::triplet<std::string, EType *, bool> p : proto->parameters)
        {
            ty = getTyFromEType(p.second);

            if (param_tys.size() <= 0 && p.first == "self" && proto->symbol->tag == stmt::node_kind::SCOPE_RES_EXPR)
            {
                ty = (getTyFromName(stmtToStr(bsc::getDerivedFromBase<expr, scope_resolution>(proto->symbol)->lhs)));
                if (p.second != nullptr)
                    ELLVM->warnLog("The 'self' special identifier has always the type of the method type", node_pos({0, 0, "<FILE>"}));
            }

            if (p.third)
                ty = ty->getPointerTo();
            param_tys.push_back(ty);
        }

        if (this->proto->symbol->tag != stmt::STRING_LITERAL_EXPR && this->proto->symbol->tag != stmt::IDENTIFIER_EXPR && this->proto->symbol->tag != stmt::SCOPE_RES_EXPR)
        {
            ELLVM->errLog("Invalid function symbol", this->proto->symbol->position);
            return nullptr;
        }

        unsigned Idx = 0;
        llvm::Function::arg_iterator AI, AE;
        bool return_stmt_encountered = false;
        bool deducted_ret_type = false;
        if (proto->symbol->tag == stmt::STRING_LITERAL_EXPR)
        {
            ELLVM->warnLog("Functions with string symbols are not recommended, because they can override Eliz's name-mangled functions", this->proto->symbol->position);
        }
        llvm::Function *func = ELLVM->createFn(
            function_name,
            llvm::FunctionType::get(getTyFromEType(proto->ret_type), param_tys, proto->variadic));

        if (proto->symbol->tag == stmt::node_kind::SCOPE_RES_EXPR)
        {
            ty = getTyFromName(stmtToStr(bsc::getDerivedFromBase<expr, scope_resolution>(proto->symbol)->lhs));
            ELLVM->createMethod(ty, func, stmtToStr(bsc::getDerivedFromBase<expr, scope_resolution>(proto->symbol)->rhs));
        }

        ELLVM->currFn = func;

        for (AI = func->arg_begin(), AE = func->arg_end(); AI != AE; ++AI, ++Idx)
        {
            AI->setName(proto->parameters[Idx].first);

            llvm::Value *alloca = ELLVM->createEntryBBAlloca(func, proto->parameters[Idx].first, param_tys[Idx]);
            ELLVM->builder->CreateStore(&(*AI), alloca);
            if (proto->parameters[Idx].third)
            {
                AI->addAttr(llvm::Attribute::AttrKind::ByRef);
            }
            namedValues[std::string(AI->getName())] = new Variable(alloca, std::string(AI->getName()));
        }

        for (stmt *s : body)
        {
            if (s == nullptr)
                continue;

            if (s->tag == RETURN_STMT)
            {
                return_stmt_encountered = true;
            }

            if (s->tag == stmt::FUNC_DEF_STMT)
            {
                ELLVM->errLog("Nested functions in Eliz are not allowed", this->proto->position);
                exit(EXIT_FAILURE);
            }

            s->codegen(CodegenConfig());
        }

        for (auto it = namedValues.begin(); it != namedValues.end(); it++)
        {
            eliz::debug("[SECTION 1] block_stmt::codegen()");
            if (it->second->getType()->isStructTy() && (structsMethods.find(it->second->getType()) != structsMethods.end()))
            {
                auto stm = structsMethods.at(it->second->getType());
                if (stm.find(OVERLOADED_OP["DESTROY"]) != stm.end())
                {
                    auto fn = stm.at(OVERLOADED_OP["DESTROY"]);
                    ELLVM->builder->CreateCall(fn, {fn->getArg(0)->hasAttribute(llvm::Attribute::ByRef) ? it->second->getPointer() : it->second->getValue()});
                }
            }
            eliz::debug("[SECTION 2] block_stmt::codegen()");
            if (it->second->getUses() == 0)
            {
                ELLVM->warnLog("'" + it->first + "' has never been used in this function", it->second->getPos());
            }
        }
        namedValues.clear();
        if (!return_stmt_encountered)
        {
            if (func->getReturnType() == ELLVM->builder->getVoidTy())
            {
                ELLVM->builder->CreateRet(nullptr);
                return nullptr;
            }

            ELLVM->warnLog("Expected at least one return statement for a non-void function", this->proto->position);
            ELLVM->builder->CreateRet(llvm::Constant::getNullValue(func->getReturnType()));
        }
        ELLVM->currFn = nullptr;

        return nullptr;
    }
    llvm::Value *numeric_literal_expr::codegen(CodegenConfig cfg)
    {
        LogInexistingMemoryAddress(cfg, this);
        if (!is_fp)
            return llvm::ConstantInt::get(ELLVM->builder->getInt32Ty(), std::round(value));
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
                ELLVM->warnLog("Unnecessary return value passed for a void function", position);

            return ELLVM->builder->CreateRet(nullptr);
        }

        eliz::debug("======= SECTION 2: return_stmt::codegen(CodegenConfig cfg) =======");

        if (!value)
        {
            eliz::debug("===== FN RET VALUE NULL : GET NULLVALUE ======");
            return ELLVM->builder->CreateRet(llvm::Constant::getNullValue(ELLVM->currFn->getReturnType()));
        }

        eliz::debug("======= SECTION 3: return_stmt::codegen(CodegenConfig cfg) =======");

        ret_value = value->codegen(CodegenConfig());

        eliz::debug("======= SECTION 4: return_stmt::codegen(CodegenConfig cfg) =======");

        if (ret_value->getType() != ELLVM->currFn->getReturnType() && eliz::debug("======= SECTION 5: return_stmt::codegen(CodegenConfig cfg) ======="))
        {
            eliz::debug("======= SECTION 6: return_stmt::codegen(CodegenConfig cfg) =======");
            ELLVM->warnLog("Return value type (" + tyToStr(ret_value->getType()) + ") does not match with the function return type (" + tyToStr(ELLVM->currFn->getReturnType()) + ")", position);
            eliz::debug("======= SECTION 7: return_stmt::codegen(CodegenConfig cfg) =======");
        }

        eliz::debug("======= END: return_stmt::codegen(CodegenConfig cfg) =======");

        return ELLVM->builder->CreateRet(castTo(ret_value, ELLVM->currFn->getReturnType()));
    }
    llvm::Value *string_literal_expr::codegen(CodegenConfig cfg)
    {
        LogInexistingMemoryAddress(cfg, this);
        return ELLVM->builder->CreateGlobalStringPtr(value, "const.str");
    }
    llvm::Value *call_expr::codegen(CodegenConfig cfg)
    {
        LogInexistingMemoryAddress(cfg, this);
        llvm::Function *func = getFn(caller, this->generic_params);
        unsigned int i = 0;
        std::vector<llvm::Value *> args_;
        eliz::debug((std::string("Caller tag: ") + std::to_string((int)caller->tag)).c_str());

        if (args.size() != func->arg_size() && !func->isVarArg() && caller->tag != stmt::MEMBER_EXPR)
        {
            ELLVM->errLog("The function '" + stmtToStr(caller) + "' parameters does not match with the call arguments", position);
            exit(1);
        }

        if (caller->tag == stmt::MEMBER_EXPR)
        {
            CodegenConfig call_cfg;
            call_cfg.load = true;
            if (!func->isVarArg())
            {
                if (func->arg_begin()->hasAttribute(llvm::Attribute::AttrKind::ByRef))
                {
                    eliz::debug("HAS ATTR: Dereferenceable");
                    call_cfg.load = false;
                }
            }
            args_.push_back(bsc::getDerivedFromBase<expr, member_expr>(caller)->object->codegen(call_cfg));
            i++;
        }

        eliz::debug("[START] Args: call");
        for (expr *arg : args)
        {
            eliz::debug("[SECTION 1] For-loop: call");
            CodegenConfig call_cfg;
            call_cfg.load = true;
            if (!func->isVarArg())
            {
                if ((func->arg_begin() + i)->hasAttribute(llvm::Attribute::AttrKind::ByRef))
                {
                    eliz::debug("HAS ATTR: Dereferenceable");
                    call_cfg.load = false;
                }
            }
            llvm::Value *tValue = arg->codegen(CodegenConfig(call_cfg));
            if (tValue != nullptr)
            {
                eliz::debug("[SECTION 1.1] tValue != nullptr: call");
                if (!func->isVarArg())
                {
                    if (tValue->getType() != (func->arg_begin() + i)->getType())
                    {
                        ELLVM->warnLog("The argument n°" + std::to_string(i + 1) + " type (" + tyToStr(tValue->getType()) + ") does not match the expected type of '" + tyToStr((func->arg_begin() + i)->getType()) + "'", arg->position);
                        tValue = castTo(tValue, (func->arg_begin() + i)->getType());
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
        return ELLVM->builder->CreateCall(func, args_);
    }
    llvm::Value *llvmdiv(llvm::Value *lhs, llvm::Value *rhs)
    {
        rhs = castTo(rhs, ELLVM->builder->getDoubleTy());
        lhs = castTo(lhs, ELLVM->builder->getDoubleTy());
        if (llvm::isa<llvm::ConstantInt>(rhs))
        {
            if (llvm::dyn_cast<llvm::ConstantInt>(rhs)->isZero())
            {
                ELLVM->errLog("Attempt to divide by zero", node_pos());
            }
        }
        else if (llvm::isa<llvm::ConstantFP>(rhs))
        {
            if (llvm::dyn_cast<llvm::ConstantFP>(rhs)->isZero())
            {
                ELLVM->errLog("Attempt to divide by zero", node_pos());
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
        ELLVM->builder->CreateCall(ELLVM->module->getOrInsertFunction("printf", llvm::FunctionType::get(
                                                                                    ELLVM->builder->getInt32Ty(),
                                                                                    ELLVM->builder->getInt8Ty()->getPointerTo(),
                                                                                    true)),
                                   {ELLVM->builder->CreateGlobalStringPtr("[ELIZ] (DivisionByZeroError): Division by zero not possible.", "zerodivcheck.msg")});
        ELLVM->builder->CreateCall(ELLVM->module->getOrInsertFunction("exit", llvm::FunctionType::get(
                                                                                  ELLVM->builder->getVoidTy(),
                                                                                  ELLVM->builder->getInt32Ty(),
                                                                                  false)),
                                   {ELLVM->builder->getInt32(1)});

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
                return ELLVM->builder->CreateCall(meth, {left, right}, "call.overload");
        }

        if (right->getType() != left->getType())
            right = castTo(right, left->getType());

        if (op.name == "PLUS")
        {
            if (left->getType()->isFloatingPointTy())
                return ELLVM->builder->CreateFAdd(left, right, "bin.fp.add");

            return ELLVM->builder->CreateAdd(left, right, "bin.add");
        }

        else if (op.name == "MINUS")
        {
            if (left->getType()->isFloatingPointTy())
                return ELLVM->builder->CreateFSub(left, right, "bin.fp.sub");

            return ELLVM->builder->CreateSub(left, right, "bin.sub");
        }

        else if (op.name == "MUL")
        {
            if (left->getType()->isFloatingPointTy())
                return ELLVM->builder->CreateFMul(left, right, "bin.fp.mul");

            return ELLVM->builder->CreateMul(left, right, "bin.mul");
        }

        else if (op.name == "DIV")
            return llvmdiv(left, right);

        else if (op.name == "LOW")
        {
            if (right->getType() != ELLVM->builder->getDoubleTy())
                right = castTo(right, ELLVM->builder->getDoubleTy());

            if (left->getType() != ELLVM->builder->getDoubleTy())
                left = castTo(left, ELLVM->builder->getDoubleTy());

            left = ELLVM->builder->CreateFCmpOLT(
                left,
                right,
                "cmp.olt");
        }
        else if (op.name == "SUP")
        {
            if (right->getType() != ELLVM->builder->getDoubleTy())
                right = castTo(right, ELLVM->builder->getDoubleTy());

            if (left->getType() != ELLVM->builder->getDoubleTy())
                left = castTo(left, ELLVM->builder->getDoubleTy());

            left = ELLVM->builder->CreateFCmpOGT(
                left,
                right,
                "cmp.ogt");
        }
        else if (op.name == "NOT_EQ")
        {
            if (right->getType() != left->getType())
                right = castTo(right, left->getType());

            if (left->getType()->isFloatingPointTy())
                left = ELLVM->builder->CreateFCmpUNE(
                    left,
                    right,
                    "fcmp.ne");

            else
                left = ELLVM->builder->CreateICmpNE(
                    left,
                    right,
                    "cmp.ne");
        }
        else if (op.name == "DOUBLE_EQ")
        {
            if (right->getType() != left->getType())
                right = castTo(right, left->getType());

            if (left->getType()->isFloatingPointTy())
                left = ELLVM->builder->CreateFCmpUNE(
                    left,
                    right,
                    "fcmp.eq");

            else
                left = ELLVM->builder->CreateICmpEQ(
                    left,
                    right,
                    "cmp.eq");
        }
        else if (op.name == "LOW_EQ")
        {
            if (right->getType() != ELLVM->builder->getDoubleTy())
                right = castTo(right, ELLVM->builder->getDoubleTy());

            if (left->getType() != ELLVM->builder->getDoubleTy())
                left = castTo(left, ELLVM->builder->getDoubleTy());

            left = ELLVM->builder->CreateFCmpOLE(
                left,
                right,
                "cmp.ole");
        }
        else if (op.name == "SUP_EQ")
        {
            if (right->getType() != ELLVM->builder->getDoubleTy())
                right = castTo(right, ELLVM->builder->getDoubleTy());

            if (left->getType() != ELLVM->builder->getDoubleTy())
                left = castTo(left, ELLVM->builder->getDoubleTy());

            left = ELLVM->builder->CreateFCmpOGE(
                left,
                right,
                "cmp.oge");
        }
        else if (op.name == "AND")
        {
            // &&/and
            left = castTo(left, ELLVM->builder->getInt1Ty());
            right = castTo(right, ELLVM->builder->getInt1Ty());

            left = ELLVM->builder->CreateAnd(left, right, "bin.and");
        }
        else if (op.name == "OR")
        {
            // ||/or
            left = castTo(left, ELLVM->builder->getInt1Ty());
            right = castTo(right, ELLVM->builder->getInt1Ty());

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

        return castTo(left, ELLVM->builder->getInt1Ty());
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
        CondV = castTo(CondV, ELLVM->builder->getInt1Ty());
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
        body->codegen(CodegenConfig());
        ELLVM->builder->CreateBr(MergeBB);

        if (ElseBB != nullptr)
        {
            ELLVM->builder->SetInsertPoint(ElseBB);
            elseBody->codegen(CodegenConfig());

            ELLVM->builder->CreateBr(MergeBB);
        }

        ELLVM->builder->SetInsertPoint(MergeBB);
        return nullptr;
    }

    llvm::Value *var_decl_stmt::codegen(CodegenConfig cfg)
    {
        eliz::debug("[START] var_decl_stmt::codegen()");
        if (namedValues.find(identifier) != namedValues.end())
        {
            ELLVM->errLog("Variable name '" + identifier + "' already in use", position);
            return nullptr;
        }

        if (!ELLVM->currFn && !this->is_global)
        {
            ELLVM->errLog("Variable declaration without scope. Try using the 'global' keyword before the declaration", position);
            return nullptr;
        }
        llvm::Type *varTy = nullptr;
        llvm::Value *v = nullptr;

        if (value != nullptr)
        {
            v = value->codegen(CodegenConfig());
        }

        if (var_type != nullptr)
            varTy = getTyFromEType(var_type);
        else if (v != nullptr && !var_type)
            varTy = v->getType();
        else
            varTy = ELLVM->builder->getInt32Ty();

        eliz::debug("[VAR_DECL] SECTION 1: " + tyToStr(varTy));

        if (namedValues.find(identifier) != namedValues.end() && varTy == namedValues[identifier]->getType())
        {
            ELLVM->errLog("A variable with the same name '" + identifier + "' and type was already declared in this scope", position);
            return nullptr;
        }

        if (is_global)
        {
            eliz::debug("START: Global Variable");
            llvm::GlobalVariable *gvar = new llvm::GlobalVariable(
                *ELLVM->module, varTy, is_constant, llvm::GlobalValue::ExternalLinkage,
                llvm::Constant::getNullValue(varTy), identifier);

            gvar->setAlignment(llvm::MaybeAlign(4));
            eliz::debug("SECTION 1: Global Variable");
            if (!static_cast<llvm::Value *>(gvar))
            {
                eliz::debug("SECTION 2: Global variable");
            }
            globalValues[identifier] = new eliz::Variable(static_cast<llvm::Value *>(gvar), identifier, true, v, is_constant, this->position);
            eliz::debug("END: Global Variable");
            return gvar;
        }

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
                        ELLVM->warnLog("Value type (" + tyToStr(member->getType()) + ") does not match with the struct member type (" + tyToStr(memberPtr->getType()->getNonOpaquePointerElementType()) + ")", position);
                        member = castTo(member, memberPtr->getType()->getNonOpaquePointerElementType());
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
                v = castTo(v, varTy);
            }
        }

        if (varTy->isPointerTy() && !v)
            ELLVM->warnLog("Pointers must always be allocated or initialized, otherwise segmentation faults may occur", position);

        eliz::debug("[SECTION 1] var_decl_stmt::codegen()");

        namedValues[identifier] = new Variable(alloca, identifier, false, v, is_constant, this->position);
        // if(namedValues.find(identifier) != namedValues.end())
        // {
        //     ELLVM->errLog("Variable '"+identifier+"' already defined", position);
        //     exit(1);
        // }
        // namedValues.insert({identifier, new Variable(alloca, identifier, false, v, is_constant)});

        eliz::debug("[SECTION 2] var_decl_stmt::codegen()");

        return alloca;
    }
    llvm::Value *identifier_expr::codegen(CodegenConfig cfg)
    {
        eliz::Variable *var = nullptr;
        var = (namedValues[symbol] != nullptr ? namedValues[symbol] : globalValues[symbol]);

        if (!var)
        {
            ELLVM->errLog("Undefined identifier symbol: '" + symbol + "'", position);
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
        var = assigne->codegen(CodegenConfig(false));

        if (!var)
        {
            ELLVM->errLog("The variable '" + stmtToStr(assigne) + "' has not been defined in this scope", position);
            exit(EXIT_FAILURE);
        }

        llvm::Value *toAssign = value->codegen(CodegenConfig());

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
            ELLVM->errLog("Unsupported assignement operator: '" + op.value + "'", position);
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
        CondV = castTo(CondV, ELLVM->builder->getInt1Ty());
        eliz::debug("After The while statement debuug");

        llvm::BasicBlock *LoopBB = ELLVM->createBB("while.loop", ELLVM->currFn);
        llvm::BasicBlock *EndBB = ELLVM->createBB("while.end", ELLVM->currFn);

        ELLVM->builder->CreateCondBr(CondV, LoopBB, EndBB);
        ELLVM->builder->SetInsertPoint(LoopBB);

        body->codegen(CodegenConfig());

        ELLVM->builder->CreateBr(CondBB);
        ELLVM->builder->SetInsertPoint(EndBB);

        return nullptr;
    }
    llvm::Value *struct_decl_stmt::codegen(CodegenConfig cfg)
    {
        if (!this->generic_params.empty())
        {
            virtualTypes[this->name] = this;
            return nullptr;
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
        typeMap[name] = llvm::StructType::create(*ELLVM->ctx, tys, "struct." + (this->generic_params.empty() ? name : name + "<" + tyToStr(typeMap[this->generic_params[0]]) + ">"));
        structsFields[typeMap[name]] = fields;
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
            llvm::Value *v = rhs->codegen(CodegenConfig(false));
            DEBUG << "[debug] " << tyToStr(v->getType()) << "\n";
            llvm::LoadInst *res = ELLVM->builder->CreateLoad(v->getType()->getNonOpaquePointerElementType(), v, "deref");
            DEBUG << "[debug] " << tyToStr(res->getType()) << "\n";
            return res;
        }
        else if (op.name == "BANG")
        {
            llvm::Value *v = rhs->codegen(CodegenConfig());
            v = castTo(v, ELLVM->builder->getInt1Ty());
            v = ELLVM->builder->CreateICmpEQ(
                v, ELLVM->builder->getInt1(0), "logical.not");
            v = castTo(v, ELLVM->builder->getInt1Ty());
            return v;
        }
        else
        {
            ELLVM->errLog("Unsupported unary operator", position);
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
            ELLVM->errLog("The '" + tyToStr(obj->getType()->getNonOpaquePointerElementType()) + "' type has no members because it is neither a structure nor a class", position);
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
        llvm::Value *memberPtr = nullptr;

        // i8** (The variable pointer / obj)
        // i8*  (The pointer itself)
        // i8 <- Load this
        if (obj->getType()->getNonOpaquePointerElementType()->isPointerTy())
        {
            memberPtr = ELLVM->builder->CreateLoad(obj->getType()->getNonOpaquePointerElementType(), obj, "subscript.ptr.load");
            memberPtr = ELLVM->builder->CreateGEP(memberPtr->getType()->getNonOpaquePointerElementType(), memberPtr, index->codegen(CodegenConfig()), "subscript.ptr");
        }
        else
        {
            llvm::Value *indices[2] = {
                llvm::ConstantInt::get(*ELLVM->ctx, llvm::APInt(32, 0, true)),
                castTo(index->codegen(CodegenConfig()), ELLVM->builder->getInt32Ty())};

            if (!indices[1])
            {
                ELLVM->errLog("Invalid index for subscript expression", position);
                exit(EXIT_FAILURE);
            }

            if (!obj)
            {
                ELLVM->errLog("Invalid object for accessing", position);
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
        std::vector<std::string> declared;
        for (stmt *s : this->body)
        {
            if (s == nullptr)
                continue;
            if (s->tag == stmt::VAR_DECL_STMT)
                declared.push_back(
                    bsc::getDerivedFromBase<stmt, var_decl_stmt>(s)->identifier);

            v = s->codegen(CodegenConfig());
        }
        eliz::debug("[VARIABLES DECLARED] " + std::to_string(declared.size()) + " block_stmt::codegen()");
        for (auto it = declared.begin(); it != declared.end(); it++)
        {
            eliz::debug("[SECTION 1] block_stmt::codegen()");
            if (namedValues[*it]->getType()->isStructTy() && (structsMethods.find(namedValues[*it]->getType()) != structsMethods.end()))
            {
                auto stm = structsMethods.at(namedValues[*it]->getType());
                if (stm.find(OVERLOADED_OP["DESTROY"]) != stm.end())
                {
                    auto fn = stm.at(OVERLOADED_OP["DESTROY"]);
                    ELLVM->builder->CreateCall(fn, {fn->getArg(0)->hasAttribute(llvm::Attribute::ByRef) ? namedValues[*it]->getPointer() : namedValues[*it]->getValue()});
                }
            }
            eliz::debug("[SECTION 2] block_stmt::codegen()");
            if (namedValues.at(*it)->getUses() == 0)
            {
                ELLVM->warnLog("'" + *it + "' has never been used in this scope", namedValues.at(*it)->getPos());
            }
            namedValues.erase(*it);
        }
        eliz::debug("[SECTION 3] block_stmt::codegen()");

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
                ELLVM->errLog("More fields than expected in struct literal", this->position);
            }

            // if (this->is_const)
            // {
            //     std::vector<llvm::Constant *> llvmValues;
            //     std::for_each(this->fields.begin(), this->fields.end(), [&](std::pair<std::string, expr *> val)
            //                   { llvmValues.push_back(bsc::getDerivedFromBase<llvm::Value, llvm::Constant>(val.second->codegen(CodegenConfig()))); });
            //     auto const_struct = llvm::ConstantStruct::get(bsc::getDerivedFromBase<llvm::Type, llvm::StructType>(ty), llvmValues);
            //     return const_struct;
            // }
        }
        llvm::AllocaInst *var = ELLVM->createEntryBBAlloca(ELLVM->currFn, "structlit", ty);
        uint64_t counter = 0;
        eliz::debug("[START] llvm::Value *struct_literal_expr::codegen() -> count: " + std::to_string(fields.size()));
        for (auto const &p : this->fields)
        {
            uint64_t fieldIdx = counter;
            if (!this->is_unnamed)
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

            llvm::Value *fieldPtr = ELLVM->builder->CreateGEP(ty, var, {ELLVM->builder->getInt32(0), ELLVM->builder->getInt32(fieldIdx)}, "structlit.access." + std::to_string(fieldIdx));
            llvm::Value *fieldVal = p.second->codegen(CodegenConfig());
            if (!fieldVal)
            {
                ELLVM->errLog("Bad value for struct literal", p.second->position);
                exit(1);
            }

            if (fieldVal->getType() != bsc::getDerivedFromBase<llvm::Type, llvm::StructType>(ty)->getTypeAtIndex(fieldIdx))
            {
                ELLVM->warnLog("Value type (" + tyToStr(fieldVal->getType()) + ") does not match with field type (" + tyToStr(bsc::getDerivedFromBase<llvm::Type, llvm::StructType>(ty)->getTypeAtIndex(fieldIdx)) + ")", this->position);
            }

            ELLVM->builder->CreateStore(fieldVal, fieldPtr);
            counter++;
        }

        if (!cfg.load)
            return var;

        return ELLVM->builder->CreateLoad(ty, var, "structlit.load");
    }
}