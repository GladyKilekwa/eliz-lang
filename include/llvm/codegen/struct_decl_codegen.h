#pragma once

namespace eliz
{
    llvm::Value *ast::StructDeclStmt::codegen(CodegenContext cfg)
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
} // namespace eliz
