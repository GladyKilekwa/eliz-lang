#pragma once
#include "transpiler.h"

namespace eliz
{
    namespace transpilers
    {
        class CCBuilder : public Transpiler
        {
        private:
            std::map<std::string, std::string> m_declared_types{
                {"bool", "_Bool"},
                {"i8", "char"},
                {"i16", "short"},
                {"i32", "int"},
                {"i64", "long long"},
                {"void", "void"}};

            std::map<std::string, std::string> m_operators{};

        public:
            CCBuilder()
            {
                type = TranspType::CC_TRANSP;
            }

            std::string tyToEquivalent(EType *ty)
            {
                if (!ty)
                    return "<type-err>";

                if (ty->tag == EType::BASE_TYPE)
                {
                    auto t = bsc::getDerivedFromBase<EType, BaseType>(ty)->id;
                    auto to_c = m_declared_types.find(t);

                    if (to_c == m_declared_types.end())
                        return t;

                    return to_c->second;
                }
                else if (ty->tag == EType::POINTER_TO)
                {
                    auto ptr = bsc::getDerivedFromBase<EType, PointerTo>(ty);
                    return tyToEquivalent(ptr->pointed) + "*";
                }
                else if (ty->tag == EType::ARRAY_OF)
                {
                    auto arr = bsc::getDerivedFromBase<EType, ArrayOf>(ty);
                    return tyToEquivalent(arr->elemType) + "*";
                }
                else
                {
                    return "<type-err>";
                }
            }

            std::string opToEquivalent(token op)
            {
                auto to_c = m_declared_types.find(op.value);

                if (to_c == m_declared_types.end())
                    return op.value;

                return to_c->second;
            }

            void buildAST(program *tree)
            {
                m_ostr << "// <Program> (" << tree->position.toString() << ")\n";
                for (auto e : tree->body)
                {
                    if (e != nullptr)
                        build(e);
                }
            }

            void buildFnDef(func_def_stmt *fn)
            {
                m_ostr
                    << "// <FunctionDefinition> (" << fn->position.toString() << ")\n"
                    << tyToEquivalent(fn->proto->ret_type) << " " << fn->proto->symbol->toString() << "(";
                std::for_each(fn->proto->parameters.begin(), fn->proto->parameters.end(), [this](bsc::triplet<eliz::identifier_expr *, eliz::EType *, bool> e)
                              { m_ostr << tyToEquivalent(e.second) << " " << stmtToStr(e.first) << ","; });
                m_ostr
                    << ") {\n";

                std::for_each(fn->body.begin(), fn->body.end(), [this](stmt *ss)
                              {
                    build(ss);
                    m_ostr << ";\n"; });
            }

            void buildBinExpr(binary_expr *exp)
            {
            }
        };
    } // namespace Transpilers
} // namespace eliz
