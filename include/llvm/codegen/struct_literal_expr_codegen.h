#pragma once

namespace eliz
{
    llvm::Value *ast::StructLiteralExpr::codegen(CodegenContext cfg)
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
        debug("[START] llvm::Value *StructLiteralExpr::codegen() -> count: " + std::to_string(fields.size()));

        if (!ty->isStructTy())
        {
            if (this->fields.empty())
            {
                ELLVM->errLog("Expected a value because the literal type is not a structure, therefore it is considered a cast", this->position);
                exit(EXIT_FAILURE);
            }

            return castTo(this->fields.begin()->second->codegen(CodegenContext()), ty, this->position);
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
                        exit(EXIT_FAILURE);
                    }
                }

                llvm::Value *fieldPtr = ELLVM->builder->CreateGEP(ty, var, {ELLVM->builder->getInt32(0), ELLVM->builder->getInt32(fieldIdx)}, "struct.literal.access." + std::to_string(fieldIdx));
                llvm::Value *fieldVal = p.second->codegen(CodegenContext(bsc::getDerivedFromBase<llvm::Type, llvm::StructType>(ty)->getTypeAtIndex(fieldIdx)));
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
} // namespace eliz
