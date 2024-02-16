#pragma once

namespace eliz
{
    namespace ast
    {
        /* Type representation */
        class EType
        {
        public:
            enum ETypeTag
            {
                UNKNOWN_TYPE,
                BASE_TYPE,
                POINTER_TO,
                ARRAY_OF,
                TUPLE_TYPE,
                GENERIC_TYPE
            } tag;
            NodePos position;
            EType()
            {
                tag = UNKNOWN_TYPE;
            }
        };

        class BaseType : public EType
        {
        public:
            std::string id;
            BaseType(std::string Identifier) : id(Identifier)
            {
                tag = BASE_TYPE;
            }
            BaseType()
            {
                tag = BASE_TYPE;
            }
        };
        class PointerTo : public EType
        {
        public:
            EType *pointed;
            PointerTo(EType *Pointed) : pointed(Pointed)
            {
                tag = POINTER_TO;
            }
            PointerTo()
            {
                tag = POINTER_TO;
            }
        };
        class ArrayOf : public EType
        {
        public:
            EType *elemType;
            uint32_t size;
            ArrayOf(EType *ElementsType, uint32_t ArraySize) : elemType(ElementsType), size(ArraySize)
            {
                tag = ARRAY_OF;
            }
            ArrayOf()
            {
                tag = ARRAY_OF;
            }
        };
        class TupleTy : public EType
        {
        public:
            std::vector<EType *> elements;

            TupleTy(std::vector<EType *> Elements) : elements(Elements)
            {
                tag = TUPLE_TYPE;
            }

            TupleTy()
            {
                tag = TUPLE_TYPE;
            }
        };
        class GenericTy : public EType
        {
        public:
            BaseType *base;
            std::vector<EType *> parameters;

            GenericTy(BaseType *Base, std::vector<EType *> GenericParameters)
                : base(Base), parameters(GenericParameters)
            {
                tag = GENERIC_TYPE;
            }

            GenericTy(std::string Base, std::vector<EType *> GenericParameters)
                : parameters(GenericParameters)
            {
                base = new BaseType(Base);
                tag = GENERIC_TYPE;
            }

            GenericTy()
            {
                tag = GENERIC_TYPE;
            }
        };

        class CodegenContext
        {
        public:
            bool load = true;
            llvm::BasicBlock *continueBB = nullptr;
            llvm::BasicBlock *endBB = nullptr;
            std::vector<llvm::Type *> genericParams;
            bool genericGen = false;
            std::string namespaceID;
            llvm::Type *ty = nullptr;
            bool modifyValue = false;

            CodegenContext(bool Load, llvm::BasicBlock *ContinueBB = nullptr, llvm::BasicBlock *EndBB = nullptr, std::vector<llvm::Type *> GenericParams = {}, std::string NamespaceID = "", llvm::Type *Type = nullptr, bool ModifyingValue = false, bool GenericGen = false) : load(Load), continueBB(ContinueBB), endBB(EndBB), genericParams(GenericParams), namespaceID(NamespaceID), ty(Type), modifyValue(ModifyingValue), genericGen(GenericGen)
            {
            }

            CodegenContext(llvm::Type *Type) : ty(Type) {}

            CodegenContext &setGeneric(std::vector<llvm::Type *> GenericParameters, bool Gen = true)
            {
                this->genericGen = Gen;
                this->genericParams = GenericParameters;

                return *this;
            }

            bool isGeneratingGen()
            {
                return this->genericGen;
            }

            CodegenContext &setContinueBB(llvm::BasicBlock *BB = nullptr)
            {
                this->continueBB = BB;

                return *this;
            }

            CodegenContext &setEndBB(llvm::BasicBlock *BB = nullptr)
            {
                this->endBB = BB;

                return *this;
            }

            CodegenContext &setLoad(bool Load = true)
            {
                this->load = Load;

                return *this;
            }

            CodegenContext(){};
            ~CodegenContext() = default;

            bool inNamespace()
            {
                return !this->namespaceID.empty();
            }

            std::string getNamespaceString()
            {
                return this->namespaceID.empty() ? "" : this->namespaceID + "::";
            }
        };

        std::string typeToStr(EType *ty);

        typedef struct node_attr
        {
        private:
            std::map<std::string, bool> mBoolAttrs;
            std::map<std::string, EType *> mTypeAttrs;
            // Other attributes will be added later
        public:
            node_attr() {}

            node_attr setAttr(std::string attrName, bool attrVal = true)
            {
                mBoolAttrs[attrName] = attrVal;
                return *this;
            }

            node_attr setAttr(std::string attrName, EType *attrVal)
            {
                mTypeAttrs[attrName] = attrVal;
                return *this;
            }

            bool hasBoolAttr(std::string attrName)
            {
                return mBoolAttrs.count(attrName) > 0;
            }

            bool hasTypeAttr(std::string attrName)
            {
                return mTypeAttrs.count(attrName) > 0;
            }

            bool getBoolAttr(std::string attrName, bool defaultValue = false)
            {
                if (hasBoolAttr(attrName))
                    return mBoolAttrs.at(attrName);

                return defaultValue;
            }

            EType *getTypeAttr(std::string attrName, EType *defaultValue = nullptr)
            {
                if (hasTypeAttr(attrName))
                    return mTypeAttrs.at(attrName);

                return defaultValue;
            }
        } node_attr;

        /* AST nodes */
        class Stmt
        {
        public:
            typedef enum NodeKind
            {
                DEFAULT = 0,
                PROGRAM,
                // Expressions
                EXPR,
                ASSIGN_EXPR,
                BINARY_EXPR,
                UNARY_EXPR,
                IDENTIFIER_EXPR,
                NUMERIC_LITERAL_EXPR,
                STRING_LITERAL_EXPR,
                BOOL_LITERAL_EXPR,
                STRUCT_LITERAL_EXPR,
                CALL_EXPR,
                MEMBER_EXPR,
                INIT_LIST_EXPR,
                SUBSCRIPT_EXPR,
                SCOPE_RES_EXPR,
                SIZEOF_EXPR,
                NULL_EXPR,
                CHAR_EXPR,
                IF_EXPR,
                // Statements
                VAR_DECL_STMT,
                FUNC_DEF_STMT,
                FUNC_PROTO_STMT,
                IF_STMT,
                RETURN_STMT,
                WHILE_STMT,
                FOR_STMT,
                SWITCH_STMT,
                STRUCT_DECL_STMT,
                ALIAS_STMT,
                IMPORT_STMT,
                BLOCK_STMT,
                CONTINUE_STMT,
                BREAK_STMT,
                MODULE_DECL,
                DEFER_STMT
            } NodeKind;
            NodeKind tag;
            NodePos position;
            node_attr attr;

            Stmt()
            {
                tag = DEFAULT;
            }
            virtual ~Stmt() {}
            virtual llvm::Value *codegen(CodegenContext)
            {
                std::cerr << "Uimplemented Stmt::codegen()\n";
                return nullptr;
            }
            virtual bsc::JSON::Object toJSON()
            {
                std::cerr << "Unimplemented Stmt::toJSON()\n";
                return {};
            }
        };

        class Program : public Stmt
        {
        public:
            std::vector<Stmt *> body;
            Program(NodePos pos = NodePos())
            {
                tag = PROGRAM;
                position = pos;
            }
            Program(std::vector<Stmt *> body, NodePos pos = NodePos())
                : body(body)
            {
                tag = PROGRAM;
                position = pos;
            }

            llvm::Value *codegen(CodegenContext);
            bsc::JSON::Object toJSON()
            {
                bsc::JSON::Object *obj = new bsc::JSON::Object;
                obj->setKey("type", new bsc::JSON::String("ProgramDecl"));
                auto children = new bsc::JSON::Array;

                for (auto c : body)
                {
                    children->insert(new bsc::JSON::Object(c->toJSON()));
                }

                obj->setKey("children", children);

                return *obj;
            }
        };

        class Expr : public Stmt
        {
        public:
            Expr()
            {
                tag = EXPR;
            }
        };

        class BinaryExpr : public Expr
        {
        public:
            Expr *lhs, *rhs;
            Token op;
            BinaryExpr(Expr *lhs, Expr *rhs, Token op)
                : lhs(lhs), rhs(rhs), op(op)
            {
                position = NodePos(lhs->position.line, lhs->position.start, rhs->position.end, lhs->position.file);
                tag = BINARY_EXPR;
            }
            BinaryExpr()
            {
                tag = BINARY_EXPR;
            }
            llvm::Value *codegen(CodegenContext);
            bsc::JSON::Object toJSON()
            {
                bsc::JSON::Object *obj = new bsc::JSON::Object;
                obj->setKey("type", new bsc::JSON::String("BinaryExpr"));
                obj->setKey("rhs", new bsc::JSON::Object(rhs->toJSON()));
                obj->setKey("lhs", new bsc::JSON::Object(lhs->toJSON()));
                obj->setKey("operator", new bsc::JSON::String(op.value));

                return *obj;
            }
        };

        class UnaryExpr : public Expr
        {
        public:
            Expr *rhs;
            Token op;
            UnaryExpr(Expr *rhs, Token op)
                : rhs(rhs), op(op)
            {
                tag = UNARY_EXPR;
            }
            UnaryExpr()
            {
                tag = UNARY_EXPR;
            }
            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class IdentifierExpr : public Expr
        {
        public:
            std::string symbol;
            IdentifierExpr(std::string symbol, NodePos pos = NodePos())
                : symbol(symbol)
            {
                tag = IDENTIFIER_EXPR;
                position = pos;
            }
            IdentifierExpr(NodePos pos = NodePos())
            {
                tag = IDENTIFIER_EXPR;
                position = pos;
            }
            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class NumericLiteralExpr : public Expr
        {
        public:
            double value;
            bool is_fp; // Is floating point
            NumericLiteralExpr(double value, bool is_fp, NodePos pos = NodePos())
                : value(value), is_fp(is_fp)
            {
                tag = NUMERIC_LITERAL_EXPR;
                position = pos;
            }

            NumericLiteralExpr(NodePos pos = NodePos())
            {
                tag = NUMERIC_LITERAL_EXPR;
                position = pos;
            }

            llvm::Value *codegen(CodegenContext);
            bsc::JSON::Object toJSON()
            {
                auto obj = new bsc::JSON::Object;
                obj->setKey("type", new bsc::JSON::String("NumericLiteral"));
                obj->setKey("value", new bsc::JSON::Number(this->value));

                return *obj;
            }
        };

        class StringLiteralExpr : public Expr
        {
        public:
            std::string value;
            StringLiteralExpr(std::string value, NodePos pos = NodePos())
                : value(value)
            {
                tag = STRING_LITERAL_EXPR;
                position = pos;
            }

            StringLiteralExpr(NodePos pos = NodePos())
            {
                tag = STRING_LITERAL_EXPR;
                position = pos;
            }
            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class BoolLiteralExpr : public Expr
        {
        public:
            bool value;
            BoolLiteralExpr(bool value, NodePos pos = NodePos())
                : value(value)
            {
                tag = BOOL_LITERAL_EXPR;
                position = pos;
            }
            BoolLiteralExpr(NodePos pos = NodePos())
            {
                tag = BOOL_LITERAL_EXPR;
                position = pos;
            }
            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class VarDeclStmt : public Stmt
        {
        public:
            bool is_constant;
            bool is_global;
            EType *var_type;
            std::string identifier;
            Expr *value;

            VarDeclStmt(NodePos pos = NodePos())
            {
                tag = VAR_DECL_STMT;
                position = pos;
            }

            VarDeclStmt(bool is_constant, bool is_global, EType *var_type, std::string identifier, Expr *value, NodePos pos = NodePos())
                : is_constant(is_constant), is_global(is_global), var_type(var_type), identifier(identifier), value(value)
            {
                tag = VAR_DECL_STMT;
                position = pos;
            }

            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        enum class FunctionSymbolType
        {
            UNDEFINED_FUNC,
            BASE_FUNC,
            METHOD_IMPL_FUNC,
            STRING_FUNC
        };

        class FunctionSymbol
        {
        public:
            FunctionSymbolType type;
            NodePos position;

            FunctionSymbol() : type(FunctionSymbolType::UNDEFINED_FUNC) {}
            virtual ~FunctionSymbol() {}

            virtual auto toString() -> std::string
            {
                return "<unknown-fn-symbol>";
            }
        };
        class BaseFn : public FunctionSymbol
        {
        public:
            EType *symbol;

            BaseFn(EType *Name) : symbol(Name)
            {
                this->type = FunctionSymbolType::BASE_FUNC;
            }

            BaseFn(IdentifierExpr *Name)
            {
                this->symbol = new BaseType(Name->symbol);
                this->type = FunctionSymbolType::BASE_FUNC;
            }

            BaseFn(std::string Name)
            {
                this->symbol = new BaseType(Name);
                this->type = FunctionSymbolType::BASE_FUNC;
            }

            BaseFn()
            {
                this->type = FunctionSymbolType::BASE_FUNC;
            }

            auto toString() -> std::string
            {
                return typeToStr(this->symbol);
            }
        };
        class StringFn : public FunctionSymbol
        {
        public:
            std::string name;

            StringFn(std::string Name) : name(Name)
            {
                this->type = FunctionSymbolType::STRING_FUNC;
            }

            StringFn()
            {
                this->type = FunctionSymbolType::STRING_FUNC;
            }

            auto toString() -> std::string
            {
                return this->name;
            }
        };
        class MethodImplFn : public FunctionSymbol
        {
        public:
            BaseFn *lhs;
            std::string rhs;

            MethodImplFn(BaseFn *Left, std::string Right) : lhs(Left), rhs(Right)
            {
                this->type = FunctionSymbolType::METHOD_IMPL_FUNC;
            }

            MethodImplFn()
            {
                this->type = FunctionSymbolType::METHOD_IMPL_FUNC;
            }

            auto toString() -> std::string
            {
                return this->lhs->toString() + "::" + this->rhs;
            }
        };

        class FuncProtoStmt : public Stmt
        {
        public:
            std::vector<bsc::triplet<IdentifierExpr *, EType *, bool>> parameters;
            FunctionSymbol *symbol;
            EType *ret_type;
            bool variadic;
            std::vector<std::string> generic_params;
            FuncProtoStmt(std::vector<bsc::triplet<IdentifierExpr *, EType *, bool>> parameters, FunctionSymbol *symbol, EType *ret_type, bool variadic = false, std::vector<std::string> generic_params = {}, NodePos pos = NodePos(), node_attr att = node_attr())
                : parameters(parameters), symbol(symbol), ret_type(ret_type), variadic(variadic), generic_params(generic_params)
            {
                tag = FUNC_PROTO_STMT;
                position = pos;
                attr = att;
            }

            FuncProtoStmt(NodePos pos = NodePos(), node_attr att = node_attr())
            {
                tag = FUNC_PROTO_STMT;
                position = pos;
                attr = att;
            }

            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class FuncDefStmt : public Stmt
        {
        public:
            FuncProtoStmt *proto;
            std::vector<Stmt *> body;
            NodePos end_pos;
            FuncDefStmt(FuncProtoStmt *proto, std::vector<Stmt *> body, NodePos pos = NodePos(), node_attr att = node_attr())
                : proto(proto), body(body)
            {
                tag = FUNC_DEF_STMT;
                position = pos;
                attr = att;
            }

            FuncDefStmt(NodePos pos = NodePos(), node_attr att = node_attr())
            {
                tag = FUNC_DEF_STMT;
                position = pos;
                attr = att;
            }

            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class AssignExpr : public Expr
        {
        public:
            Expr *assigne;
            Expr *value;
            Token op;
            AssignExpr(NodePos pos = NodePos())
            {
                tag = ASSIGN_EXPR;
                position = pos;
            }
            AssignExpr(Expr *assigne, Expr *value, Token op, NodePos pos = NodePos())
                : assigne(assigne), value(value), op(op)
            {
                tag = ASSIGN_EXPR;
                position = pos;
            }
            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class CallExpr : public Expr
        {
        public:
            std::vector<EType *> generic_params;
            std::vector<Expr *> args;
            Expr *caller;
            CallExpr()
            {
                tag = CALL_EXPR;
            }
            CallExpr(std::vector<Expr *> args, Expr *caller, std::vector<EType *> generic_params = {})
                : args(args), caller(caller), generic_params(generic_params)
            {
                tag = CALL_EXPR;
            }
            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class MemberExpr : public Expr
        {
        public:
            Expr *object;
            Expr *prop;
            MemberExpr()
            {
                tag = MEMBER_EXPR;
            }
            MemberExpr(Expr *object, Expr *prop)
                : object(object), prop(prop)
            {
                tag = MEMBER_EXPR;
            }
            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class ReturnStmt : public Stmt
        {
        public:
            Expr *value;
            ReturnStmt(Expr *value, NodePos pos = NodePos())
                : value(value)
            {
                tag = RETURN_STMT;
                position = pos;
            }
            ReturnStmt(NodePos pos = NodePos())
            {
                tag = RETURN_STMT;
                position = pos;
            }
            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class IfStmt : public Stmt
        {
        public:
            Expr *condition;
            Stmt *body;
            Stmt *elseBody;
            IfStmt(Expr *condition, Stmt *body, Stmt *elseBody = nullptr)
                : condition(condition), body(body), elseBody(elseBody)
            {
                tag = IF_STMT;
            }
            IfStmt()
            {
                tag = IF_STMT;
            }
            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class StructDeclStmt : public Stmt
        {
        public:
            std::string name;
            std::vector<std::string> generic_params;
            std::vector<std::pair<std::string, EType *>> types;
            bool is_opaque;
            StructDeclStmt(std::string name, std::vector<std::pair<std::string, EType *>> types, std::vector<std::string> generic_params, bool is_opaque = false)
                : name(name), types(types), generic_params(generic_params), is_opaque(is_opaque)
            {
                tag = STRUCT_DECL_STMT;
            }
            StructDeclStmt(std::string name, std::vector<std::pair<std::string, EType *>> types)
                : name(name), types(types)
            {
                tag = STRUCT_DECL_STMT;
            }
            StructDeclStmt()
            {
                tag = STRUCT_DECL_STMT;
            }
            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class WhileStmt : public Stmt
        {
        public:
            Expr *condition;
            Stmt *body;
            WhileStmt(Expr *condition, Stmt *body)
                : condition(condition), body(body)
            {
                tag = WHILE_STMT;
            }
            WhileStmt()
            {
                tag = WHILE_STMT;
            }
            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class InitListExpr : public Expr
        {
        public:
            std::vector<Expr *> values;
            InitListExpr(std::vector<Expr *> values)
                : values(values)
            {
                tag = INIT_LIST_EXPR;
            }
            InitListExpr(std::initializer_list<Expr *> valuesList)
            {
                for (Expr *e : valuesList)
                {
                    values.push_back(e);
                }
                tag = INIT_LIST_EXPR;
            }
            InitListExpr()
            {
                tag = INIT_LIST_EXPR;
            }
            llvm::Value *codegen(CodegenContext)
            {
                return nullptr;
            }
            // bsc::JSON::Object toJSON();
        };

        class SubscriptExpr : public Expr
        {
        public:
            Expr *object;
            Expr *index;
            SubscriptExpr(Expr *object, Expr *index)
                : object(object), index(index)
            {
                tag = SUBSCRIPT_EXPR;
            }
            SubscriptExpr()
            {
                tag = SUBSCRIPT_EXPR;
            }
            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class AliasStmt : public Stmt
        {
        public:
            std::string identifier;
            EType *type;

            AliasStmt(std::string identifier, EType *type)
                : identifier(identifier), type(type)
            {
                tag = ALIAS_STMT;
            }
            AliasStmt()
            {
                tag = ALIAS_STMT;
            }
            llvm::Value *codegen(CodegenContext);
        };

        class ImportStmt : public Stmt
        {
        public:
            std::string path;

            ImportStmt(std::string path)
                : path(path)
            {
                tag = IMPORT_STMT;
            }
            ImportStmt()
            {
                tag = IMPORT_STMT;
            }
            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class ScopeResolutionExpr : public Expr
        {
        public:
            Expr *lhs;
            Expr *rhs;
            ScopeResolutionExpr(Expr *lhs, Expr *rhs)
                : rhs(rhs), lhs(lhs)
            {
                tag = SCOPE_RES_EXPR;
            }
            ScopeResolutionExpr()
            {
                tag = SCOPE_RES_EXPR;
            }
            // bsc::JSON::Object toJSON();
        };

        class BlockStmt : public Stmt
        {
        public:
            std::vector<Stmt *> body;
            BlockStmt(std::vector<Stmt *> body)
                : body(body)
            {
                tag = BLOCK_STMT;
            }

            BlockStmt()
            {
                tag = BLOCK_STMT;
            }

            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class ContinueStmt : public Stmt
        {
        public:
            ContinueStmt(NodePos pos = NodePos())
            {
                tag = CONTINUE_STMT;
                position = pos;
            }

            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class SizeofExpr : public Expr
        {
        public:
            bool is_expr = true;
            std::variant<EType *, Expr *> value;

            SizeofExpr(EType *ty, NodePos pos = NodePos())
            {
                value = ty;
                is_expr = false;
                tag = SIZEOF_EXPR;
                position = pos;
            }

            SizeofExpr(Expr *exp, NodePos pos = NodePos())
            {
                value = exp;
                tag = SIZEOF_EXPR;
                position = pos;
            }

            SizeofExpr(NodePos pos = NodePos())
            {
                tag = SIZEOF_EXPR;
                position = pos;
            }
            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class BreakStmt : public Stmt
        {
        public:
            BreakStmt(NodePos pos = NodePos())
            {
                tag = BREAK_STMT;
                position = pos;
            }

            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class StructLiteralExpr : public Expr
        {
        public:
            EType *struct_type;
            std::map<std::string, Expr *> fields;
            bool is_unnamed = false;
            bool is_cast = false;
            bool is_const = false;

            StructLiteralExpr(EType *Type, std::map<std::string, Expr *> Fields, bool isUnnamed = false, bool isCast = false, bool isConst = false, NodePos pos = NodePos())
                : struct_type(Type), fields(Fields), is_unnamed(isUnnamed), is_cast(isCast), is_const(isConst)
            {
                tag = STRUCT_LITERAL_EXPR;
                position = pos;
            }

            StructLiteralExpr(NodePos pos = NodePos())
            {
                tag = STRUCT_LITERAL_EXPR;
                position = pos;
            }

            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class NullExpr : public Expr
        {
        public:
            NullExpr(NodePos pos = NodePos())
            {
                tag = NULL_EXPR;
                position = pos;
            }

            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class CharExpr : public Expr
        {
        public:
            char value;

            CharExpr(char Value, NodePos pos = NodePos()) : value(Value)
            {
                tag = CHAR_EXPR;
                position = pos;
            }

            CharExpr(NodePos pos = NodePos())
            {
                tag = CHAR_EXPR;
                position = pos;
            }

            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class IfExpr : public Expr
        {
        public:
            Expr *cond;
            Expr *then_val;
            Expr *else_val;

            IfExpr(Expr *Condition = nullptr, Expr *ThenValue = nullptr, Expr *ElseValue = nullptr, NodePos pos = NodePos())
                : cond(Condition), then_val(ThenValue), else_val(ElseValue)
            {
                tag = IF_EXPR;
                position = pos;
            }

            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        class ModuleDeclStmt : public Stmt
        {
        public:
            IdentifierExpr *module_name;

            ModuleDeclStmt(IdentifierExpr *ModuleName = nullptr, NodePos pos = NodePos())
                : module_name(ModuleName)
            {
                tag = MODULE_DECL;
                position = pos;
            }

            llvm::Value *codegen(CodegenContext)
            {
                return nullptr;
            }
            // bsc::JSON::Object toJSON();
        };

        class DeferStmt : public Stmt
        {
        public:
            Stmt *body;

            DeferStmt(Stmt *Body, NodePos pos = NodePos())
                : body(Body)
            {
                tag = DEFER_STMT;
                position = pos;
            }

            DeferStmt(NodePos pos = NodePos())
            {
                tag = DEFER_STMT;
                position = pos;
            }

            llvm::Value *codegen(CodegenContext);
            // bsc::JSON::Object toJSON();
        };

        std::string typeToStr(EType *ty)
        {
            if (!ty)
                return "<unknown-type>";

            std::string temp;
            switch (ty->tag)
            {
            case EType::ETypeTag::BASE_TYPE:
                return (bsc::getDerivedFromBase<EType, BaseType>(ty))->id;
            case EType::ETypeTag::POINTER_TO:
                return std::string("*") + typeToStr(bsc::getDerivedFromBase<EType, PointerTo>(ty)->pointed);
            case EType::ETypeTag::ARRAY_OF:
                return std::string("[") + std::to_string(bsc::getDerivedFromBase<EType, ArrayOf>(ty)->size) + "]" + (typeToStr(bsc::getDerivedFromBase<EType, ArrayOf>(ty)->elemType));
            case EType::GENERIC_TYPE:
                return typeToStr(bsc::getDerivedFromBase<EType, GenericTy>(ty)->base) + "<" + bsc::join(bsc::transformTo<EType *, std::string>(bsc::getDerivedFromBase<EType, GenericTy>(ty)->parameters, typeToStr), ", ") + ">";
            case EType::ETypeTag::UNKNOWN_TYPE:
            default:
                return "<unknown-type>";
            }
        }

        std::string stmtToStr(Stmt *s)
        {
            switch (s->tag)
            {
            case Stmt::IDENTIFIER_EXPR:
                return bsc::getDerivedFromBase<Stmt, IdentifierExpr>(s)->symbol;

            case Stmt::MEMBER_EXPR:
            {
                std::string res;
                MemberExpr *cast = bsc::getDerivedFromBase<Stmt, MemberExpr>(s);
                res += stmtToStr(cast->object);
                res += ".";
                res += stmtToStr(cast->prop);
                return res;
            }

            case Stmt::SCOPE_RES_EXPR:
            {
                ScopeResolutionExpr *cast = bsc::getDerivedFromBase<Stmt, ScopeResolutionExpr>(s);
                return stmtToStr(cast->lhs) + "::" + stmtToStr(cast->rhs);
            }

            case Stmt::STRING_LITERAL_EXPR:
                return "\"" + bsc::getDerivedFromBase<Stmt, StringLiteralExpr>(s)->value + "\"";

            case Stmt::NUMERIC_LITERAL_EXPR:
                return bsc::getDerivedFromBase<Stmt, NumericLiteralExpr>(s)->is_fp ? std::to_string(bsc::getDerivedFromBase<Stmt, NumericLiteralExpr>(s)->value) : std::to_string((uint64_t)std::round(bsc::getDerivedFromBase<Stmt, NumericLiteralExpr>(s)->value));

            case Stmt::RETURN_STMT:
                return "return " + stmtToStr(bsc::getDerivedFromBase<Stmt, ReturnStmt>(s)->value);

            case Stmt::NULL_EXPR:
                return "null";

            case Stmt::CHAR_EXPR:
                return "'" + std::string(1, bsc::getDerivedFromBase<Stmt, CharExpr>(s)->value) + "'";

            case Stmt::CALL_EXPR:
                return stmtToStr(bsc::getDerivedFromBase<Stmt, CallExpr>(s)->caller) + (!bsc::getDerivedFromBase<Stmt, CallExpr>(s)->generic_params.empty() ? "!<" + bsc::join<std::string>(bsc::transformTo<EType *, std::string>(bsc::getDerivedFromBase<Stmt, CallExpr>(s)->generic_params, typeToStr), ", ") + ">" : "") + "(" + bsc::join<std::string>(bsc::transformTo<Expr *, std::string>(bsc::getDerivedFromBase<Stmt, CallExpr>(s)->args, stmtToStr), ", ") + ")";

            case Stmt::UNARY_EXPR:
                return bsc::getDerivedFromBase<Stmt, UnaryExpr>(s)->op.value + stmtToStr(bsc::getDerivedFromBase<Stmt, UnaryExpr>(s)->rhs);

            default:
                return "<tag-" + std::to_string((int)s->tag) + ">";
                std::cerr << "AST Node (" << s->tag << ") string not implemented\n";
                break;
            }
        }
    }

    class Module;
}