#pragma once

namespace eliz
{
    llvm::Value *ast::IdentifierExpr::codegen(CodegenContext cfg)
    {
        eliz::Variable *var = nullptr;
        if (ELLVM->currScope != nullptr)
            var = (ELLVM->currScope->hasVar(symbol) ? ELLVM->currScope->findVar(symbol) : globalValues[symbol]);
        else {
            var = globalValues[symbol];
        }

        if (!var)
        {
            std::string closest;
            
            if (ELLVM->currScope != nullptr) {
                // Did you mean ??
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
            }

            ELLVM->errLog("Undefined identifier symbol: '" + symbol + "'", position, (closest.empty() ? std::nullopt : std::optional<std::string>("Did you mean: '" + closest + "' ?")));
            exit(EXIT_FAILURE);
        }

        if (cfg.modifyValue && var->isConst())
        {
            ELLVM->errLog("Attempt to change the value of a constant variable", position);
            exit(EXIT_FAILURE);
        }

        if (!cfg.load)
            return var->getPointer();

        return var->getValue();
    }
} // namespace eliz
