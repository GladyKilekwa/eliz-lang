#pragma once
namespace eliz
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
        node_pos position;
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

    class CodegenConfig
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

        CodegenConfig(bool Load, llvm::BasicBlock *ContinueBB = nullptr, llvm::BasicBlock *EndBB = nullptr, std::vector<llvm::Type *> GenericParams = {}, std::string NamespaceID = "", llvm::Type *Type = nullptr, bool ModifyingValue = false, bool GenericGen = false) : load(Load), continueBB(ContinueBB), endBB(EndBB), genericParams(GenericParams), namespaceID(NamespaceID), ty(Type), modifyValue(ModifyingValue), genericGen(GenericGen)
        {
        }

        CodegenConfig(llvm::Type *Type) : ty(Type) {}

        CodegenConfig &setGeneric(std::vector<llvm::Type *> GenericParameters, bool Gen = true)
        {
            this->genericGen = Gen;
            this->genericParams = GenericParameters;

            return *this;
        }

        bool isGeneratingGen()
        {
            return this->genericGen;
        }

        CodegenConfig &setContinueBB(llvm::BasicBlock *BB = nullptr)
        {
            this->continueBB = BB;

            return *this;
        }

        CodegenConfig &setEndBB(llvm::BasicBlock *BB = nullptr)
        {
            this->endBB = BB;

            return *this;
        }

        CodegenConfig &setLoad(bool Load = true)
        {
            this->load = Load;

            return *this;
        }

        CodegenConfig(){};
        ~CodegenConfig() = default;

        bool inNamespace()
        {
            return !this->namespaceID.empty();
        }

        std::string getNamespaceString()
        {
            return this->namespaceID.empty() ? "" : this->namespaceID + "::";
        }
    };

    std::string typeToStr(eliz::EType *ty);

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

    class stmt;

    class expr;
    class binary_expr;
    class unary_expr;
    class identifier_expr;
    class numeric_literal_expr;
    class string_literal_expr;
    class bool_literal_expr;
    class assign_expr;
    class call_expr;
    class member_expr;
    class null_expr;
    class char_expr;
    class if_expr;

    class program;
    class var_decl_stmt;
    class func_proto_stmt;
    class func_def_stmt;
    class return_stmt;
    class if_stmt;
    class struct_decl_stmt;
    class while_stmt;
    //...

    /* AST nodes */
    class stmt
    {
    public:
        typedef enum node_kind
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
            NAMESPACE_DECL,
            MODULE_DECL,
            DEFER_STMT
        } node_kind;
        node_kind tag;
        node_pos position;
        node_attr attr;

        stmt()
        {
            tag = DEFAULT;
        }
        virtual ~stmt() {}
        virtual llvm::Value *codegen(CodegenConfig)
        {
            std::cerr << "Uimplemented stmt::codegen()\n";
            return nullptr;
        }
    };

    class program : public stmt
    {
    public:
        std::vector<stmt *> body;
        program(node_pos pos = node_pos())
        {
            tag = PROGRAM;
            position = pos;
        }
        program(std::vector<stmt *> body, node_pos pos = node_pos())
            : body(body)
        {
            tag = PROGRAM;
            position = pos;
        }
        llvm::Value *codegen(CodegenConfig);
    };

    class expr : public stmt
    {
    public:
        expr()
        {
            tag = EXPR;
        }
    };

    class binary_expr : public expr
    {
    public:
        expr *lhs, *rhs;
        token op;
        binary_expr(expr *lhs, expr *rhs, token op)
            : lhs(lhs), rhs(rhs), op(op)
        {
            position = node_pos(lhs->position.line, lhs->position.start, rhs->position.end, lhs->position.file);
            tag = BINARY_EXPR;
        }
        binary_expr()
        {
            tag = BINARY_EXPR;
        }
        llvm::Value *codegen(CodegenConfig);
    };

    class unary_expr : public expr
    {
    public:
        expr *rhs;
        token op;
        unary_expr(expr *rhs, token op)
            : rhs(rhs), op(op)
        {
            tag = UNARY_EXPR;
        }
        unary_expr()
        {
            tag = UNARY_EXPR;
        }
        llvm::Value *codegen(CodegenConfig);
    };

    class identifier_expr : public expr
    {
    public:
        std::string symbol;
        identifier_expr(std::string symbol, node_pos pos = node_pos())
            : symbol(symbol)
        {
            tag = IDENTIFIER_EXPR;
            position = pos;
        }
        identifier_expr(node_pos pos = node_pos())
        {
            tag = IDENTIFIER_EXPR;
            position = pos;
        }
        llvm::Value *codegen(CodegenConfig);
    };

    class numeric_literal_expr : public expr
    {
    public:
        double value;
        bool is_fp; // Is floating point
        numeric_literal_expr(double value, bool is_fp, node_pos pos = node_pos())
            : value(value), is_fp(is_fp)
        {
            tag = NUMERIC_LITERAL_EXPR;
            position = pos;
        }

        numeric_literal_expr(node_pos pos = node_pos())
        {
            tag = NUMERIC_LITERAL_EXPR;
            position = pos;
        }

        llvm::Value *codegen(CodegenConfig);
    };

    class string_literal_expr : public expr
    {
    public:
        std::string value;
        string_literal_expr(std::string value, node_pos pos = node_pos())
            : value(value)
        {
            tag = STRING_LITERAL_EXPR;
            position = pos;
        }

        string_literal_expr(node_pos pos = node_pos())
        {
            tag = STRING_LITERAL_EXPR;
            position = pos;
        }
        llvm::Value *codegen(CodegenConfig);
    };

    class bool_literal_expr : public expr
    {
    public:
        bool value;
        bool_literal_expr(bool value, node_pos pos = node_pos())
            : value(value)
        {
            tag = BOOL_LITERAL_EXPR;
            position = pos;
        }
        bool_literal_expr(node_pos pos = node_pos())
        {
            tag = BOOL_LITERAL_EXPR;
            position = pos;
        }
        llvm::Value *codegen(CodegenConfig);
    };

    class var_decl_stmt : public stmt
    {
    public:
        bool is_constant;
        bool is_global;
        EType *var_type;
        std::string identifier;
        expr *value;

        var_decl_stmt(node_pos pos = node_pos())
        {
            tag = VAR_DECL_STMT;
            position = pos;
        }

        var_decl_stmt(bool is_constant, bool is_global, EType *var_type, std::string identifier, expr *value, node_pos pos = node_pos())
            : is_constant(is_constant), is_global(is_global), var_type(var_type), identifier(identifier), value(value)
        {
            tag = VAR_DECL_STMT;
            position = pos;
        }

        llvm::Value *codegen(CodegenConfig);
    };

    typedef enum FunctionSymbolType
    {
        UNDEFINED_FUNC,
        BASE_FUNC,
        METHOD_IMPL_FUNC,
        STRING_FUNC
    } FunctionSymbolType;

    class FunctionSymbol
    {
    public:
        FunctionSymbolType type;
        node_pos position;

        FunctionSymbol() : type(UNDEFINED_FUNC) {}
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

        BaseFn(identifier_expr *Name)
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

    class func_proto_stmt : public stmt
    {
    public:
        std::vector<bsc::triplet<identifier_expr *, EType *, bool>> parameters;
        FunctionSymbol *symbol;
        EType *ret_type;
        bool variadic;
        std::vector<std::string> generic_params;
        func_proto_stmt(std::vector<bsc::triplet<identifier_expr *, EType *, bool>> parameters, FunctionSymbol *symbol, EType *ret_type, bool variadic = false, std::vector<std::string> generic_params = {}, node_pos pos = node_pos(), node_attr att = node_attr())
            : parameters(parameters), symbol(symbol), ret_type(ret_type), variadic(variadic), generic_params(generic_params)
        {
            tag = FUNC_PROTO_STMT;
            position = pos;
            attr = att;
        }

        func_proto_stmt(node_pos pos = node_pos(), node_attr att = node_attr())
        {
            tag = FUNC_PROTO_STMT;
            position = pos;
            attr = att;
        }

        llvm::Value *codegen(CodegenConfig);
    };

    class func_def_stmt : public stmt
    {
    public:
        func_proto_stmt *proto;
        std::vector<stmt *> body;
        func_def_stmt(func_proto_stmt *proto, std::vector<stmt *> body, node_pos pos = node_pos(), node_attr att = node_attr())
            : proto(proto), body(body)
        {
            tag = FUNC_DEF_STMT;
            position = pos;
            attr = att;
        }

        func_def_stmt(node_pos pos = node_pos(), node_attr att = node_attr())
        {
            tag = FUNC_DEF_STMT;
            position = pos;
            attr = att;
        }

        llvm::Value *codegen(CodegenConfig);
    };

    class assign_expr : public expr
    {
    public:
        expr *assigne;
        expr *value;
        token op;
        assign_expr(node_pos pos = node_pos())
        {
            tag = ASSIGN_EXPR;
            position = pos;
        }
        assign_expr(expr *assigne, expr *value, token op, node_pos pos = node_pos())
            : assigne(assigne), value(value), op(op)
        {
            tag = ASSIGN_EXPR;
            position = pos;
        }
        llvm::Value *codegen(CodegenConfig);
    };

    class call_expr : public expr
    {
    public:
        std::vector<EType *> generic_params;
        std::vector<expr *> args;
        expr *caller;
        call_expr()
        {
            tag = CALL_EXPR;
        }
        call_expr(std::vector<expr *> args, expr *caller, std::vector<EType *> generic_params = {})
            : args(args), caller(caller), generic_params(generic_params)
        {
            tag = CALL_EXPR;
        }
        llvm::Value *codegen(CodegenConfig);
    };

    class member_expr : public expr
    {
    public:
        expr *object;
        expr *prop;
        member_expr()
        {
            tag = MEMBER_EXPR;
        }
        member_expr(expr *object, expr *prop)
            : object(object), prop(prop)
        {
            tag = MEMBER_EXPR;
        }
        llvm::Value *codegen(CodegenConfig);
    };

    class return_stmt : public stmt
    {
    public:
        expr *value;
        return_stmt(expr *value, node_pos pos = node_pos())
            : value(value)
        {
            tag = RETURN_STMT;
            position = pos;
        }
        return_stmt(node_pos pos = node_pos())
        {
            tag = RETURN_STMT;
            position = pos;
        }
        llvm::Value *codegen(CodegenConfig);
    };

    class if_stmt : public stmt
    {
    public:
        expr *condition;
        stmt *body;
        stmt *elseBody;
        if_stmt(expr *condition, stmt *body, stmt *elseBody = nullptr)
            : condition(condition), body(body), elseBody(elseBody)
        {
            tag = IF_STMT;
        }
        if_stmt()
        {
            tag = IF_STMT;
        }
        llvm::Value *codegen(CodegenConfig);
    };

    class struct_decl_stmt : public stmt
    {
    public:
        std::string name;
        std::vector<std::string> generic_params;
        std::vector<std::pair<std::string, EType *>> types;
        bool is_opaque;
        struct_decl_stmt(std::string name, std::vector<std::pair<std::string, EType *>> types, std::vector<std::string> generic_params, bool is_opaque = false)
            : name(name), types(types), generic_params(generic_params), is_opaque(is_opaque)
        {
            tag = STRUCT_DECL_STMT;
        }
        struct_decl_stmt(std::string name, std::vector<std::pair<std::string, EType *>> types)
            : name(name), types(types)
        {
            tag = STRUCT_DECL_STMT;
        }
        struct_decl_stmt()
        {
            tag = STRUCT_DECL_STMT;
        }
        llvm::Value *codegen(CodegenConfig);
    };

    class while_stmt : public stmt
    {
    public:
        expr *condition;
        stmt *body;
        while_stmt(expr *condition, stmt *body)
            : condition(condition), body(body)
        {
            tag = WHILE_STMT;
        }
        while_stmt()
        {
            tag = WHILE_STMT;
        }
        llvm::Value *codegen(CodegenConfig);
    };

    class init_list_expr : public expr
    {
    public:
        std::vector<expr *> values;
        init_list_expr(std::vector<expr *> values)
            : values(values)
        {
            tag = INIT_LIST_EXPR;
        }
        init_list_expr(std::initializer_list<expr *> valuesList)
        {
            for (expr *e : valuesList)
            {
                values.push_back(e);
            }
            tag = INIT_LIST_EXPR;
        }
        init_list_expr()
        {
            tag = INIT_LIST_EXPR;
        }
        llvm::Value *codegen(CodegenConfig)
        {
            return nullptr;
        }
    };

    class subscript_expr : public expr
    {
    public:
        expr *object;
        expr *index;
        subscript_expr(expr *object, expr *index)
            : object(object), index(index)
        {
            tag = SUBSCRIPT_EXPR;
        }
        subscript_expr()
        {
            tag = SUBSCRIPT_EXPR;
        }
        llvm::Value *codegen(CodegenConfig);
    };

    class alias_stmt : public stmt
    {
    public:
        std::string identifier;
        EType *type;

        alias_stmt(std::string identifier, EType *type)
            : identifier(identifier), type(type)
        {
            tag = ALIAS_STMT;
        }
        alias_stmt()
        {
            tag = ALIAS_STMT;
        }
        llvm::Value *codegen(CodegenConfig);
    };

    class import_stmt : public stmt
    {
    public:
        std::string path;

        import_stmt(std::string path)
            : path(path)
        {
            tag = IMPORT_STMT;
        }
        import_stmt()
        {
            tag = IMPORT_STMT;
        }
        llvm::Value *codegen(CodegenConfig);
    };

    class scope_resolution : public expr
    {
    public:
        expr *lhs;
        expr *rhs;
        scope_resolution(expr *lhs, expr *rhs)
            : rhs(rhs), lhs(lhs)
        {
            tag = SCOPE_RES_EXPR;
        }
        scope_resolution()
        {
            tag = SCOPE_RES_EXPR;
        }
    };

    class block_stmt : public stmt
    {
    public:
        std::vector<stmt *> body;
        block_stmt(std::vector<stmt *> body)
            : body(body)
        {
            tag = BLOCK_STMT;
        }

        block_stmt()
        {
            tag = BLOCK_STMT;
        }

        llvm::Value *codegen(CodegenConfig);
    };

    class continue_stmt : public stmt
    {
    public:
        continue_stmt(node_pos pos = node_pos())
        {
            tag = CONTINUE_STMT;
            position = pos;
        }

        llvm::Value *codegen(CodegenConfig);
    };

    class sizeof_expr : public expr
    {
    public:
        bool is_expr = true;
        std::variant<EType *, expr *> value;

        sizeof_expr(EType *ty, node_pos pos = node_pos())
        {
            value = ty;
            is_expr = false;
            tag = SIZEOF_EXPR;
            position = pos;
        }

        sizeof_expr(expr *exp, node_pos pos = node_pos())
        {
            value = exp;
            tag = SIZEOF_EXPR;
            position = pos;
        }

        sizeof_expr(node_pos pos = node_pos())
        {
            tag = SIZEOF_EXPR;
            position = pos;
        }
        llvm::Value *codegen(CodegenConfig);
    };

    class break_stmt : public stmt
    {
    public:
        break_stmt(node_pos pos = node_pos())
        {
            tag = BREAK_STMT;
            position = pos;
        }

        llvm::Value *codegen(CodegenConfig);
    };

    class struct_literal_expr : public expr
    {
    public:
        EType *struct_type;
        std::map<std::string, expr *> fields;
        bool is_unnamed = false;
        bool is_cast = false;
        bool is_const = false;

        struct_literal_expr(EType *Type, std::map<std::string, expr *> Fields, bool isUnnamed = false, bool isCast = false, bool isConst = false, node_pos pos = node_pos())
            : struct_type(Type), fields(Fields), is_unnamed(isUnnamed), is_cast(isCast), is_const(isConst)
        {
            tag = STRUCT_LITERAL_EXPR;
            position = pos;
        }

        struct_literal_expr(node_pos pos = node_pos())
        {
            tag = STRUCT_LITERAL_EXPR;
            position = pos;
        }

        llvm::Value *codegen(CodegenConfig);
    };

    class namespace_decl : public stmt
    {
    public:
        identifier_expr *name;
        std::vector<stmt *> body;

        namespace_decl(identifier_expr *Name, std::vector<stmt *> Body)
            : name(Name), body(Body)
        {
            tag = NAMESPACE_DECL;
        }

        namespace_decl()
        {
            tag = NAMESPACE_DECL;
        }

        llvm::Value *codegen(CodegenConfig);
    };

    class null_expr : public expr
    {
    public:
        null_expr(node_pos pos = node_pos())
        {
            tag = NULL_EXPR;
            position = pos;
        }

        llvm::Value *codegen(CodegenConfig);
    };

    class char_expr : public expr
    {
    public:
        char value;

        char_expr(char Value, node_pos pos = node_pos()) : value(Value)
        {
            tag = CHAR_EXPR;
            position = pos;
        }

        char_expr(node_pos pos = node_pos())
        {
            tag = CHAR_EXPR;
            position = pos;
        }

        llvm::Value *codegen(CodegenConfig);
    };

    class if_expr : public expr
    {
    public:
        expr *cond;
        expr *then_val;
        expr *else_val;

        if_expr(expr *Condition = nullptr, expr *ThenValue = nullptr, expr *ElseValue = nullptr, node_pos pos = node_pos())
            : cond(Condition), then_val(ThenValue), else_val(ElseValue)
        {
            tag = IF_EXPR;
            position = pos;
        }

        llvm::Value *codegen(CodegenConfig);
    };

    class module_decl : public stmt
    {
    public:
        identifier_expr *module_name;

        module_decl(identifier_expr *ModuleName = nullptr, node_pos pos = node_pos())
            : module_name(ModuleName)
        {
            tag = MODULE_DECL;
            position = pos;
        }

        llvm::Value *codegen(CodegenConfig)
        {
            return nullptr;
        }
    };

    class defer_stmt : public stmt
    {
    public:
        stmt *body;

        defer_stmt(stmt *Body, node_pos pos = node_pos())
            : body(Body)
        {
            tag = DEFER_STMT;
            position = pos;
        }

        defer_stmt(node_pos pos = node_pos())
        {
            tag = DEFER_STMT;
            position = pos;
        }

        llvm::Value *codegen(CodegenConfig);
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

    std::string stmtToStr(stmt *s)
    {
        switch (s->tag)
        {
        case stmt::IDENTIFIER_EXPR:
            return bsc::getDerivedFromBase<stmt, identifier_expr>(s)->symbol;

        case stmt::MEMBER_EXPR:
        {
            std::string res;
            member_expr *cast = bsc::getDerivedFromBase<stmt, member_expr>(s);
            res += stmtToStr(cast->object);
            res += ".";
            res += stmtToStr(cast->prop);
            return res;
        }

        case stmt::SCOPE_RES_EXPR:
        {
            scope_resolution *cast = bsc::getDerivedFromBase<stmt, scope_resolution>(s);
            return stmtToStr(cast->lhs) + "::" + stmtToStr(cast->rhs);
        }

        case stmt::STRING_LITERAL_EXPR:
            return "\"" + bsc::getDerivedFromBase<stmt, string_literal_expr>(s)->value + "\"";

        case stmt::NUMERIC_LITERAL_EXPR:
            return bsc::getDerivedFromBase<stmt, numeric_literal_expr>(s)->is_fp ? std::to_string(bsc::getDerivedFromBase<stmt, numeric_literal_expr>(s)->value) : std::to_string((uint64_t)std::round(bsc::getDerivedFromBase<stmt, numeric_literal_expr>(s)->value));

        case stmt::RETURN_STMT:
            return "return " + stmtToStr(bsc::getDerivedFromBase<stmt, return_stmt>(s)->value);

        case stmt::NULL_EXPR:
            return "null";

        case stmt::CHAR_EXPR:
            return "'" + std::string(1, bsc::getDerivedFromBase<stmt, char_expr>(s)->value) + "'";

        case stmt::CALL_EXPR:
            return stmtToStr(bsc::getDerivedFromBase<stmt, call_expr>(s)->caller) + (!bsc::getDerivedFromBase<stmt, call_expr>(s)->generic_params.empty() ? "!<" + bsc::join<std::string>(bsc::transformTo<EType *, std::string>(bsc::getDerivedFromBase<stmt, call_expr>(s)->generic_params, typeToStr), ", ") + ">" : "") + "(" + bsc::join<std::string>(bsc::transformTo<expr *, std::string>(bsc::getDerivedFromBase<stmt, call_expr>(s)->args, stmtToStr), ", ") + ")";

        case stmt::UNARY_EXPR:
            return bsc::getDerivedFromBase<stmt, unary_expr>(s)->op.value + stmtToStr(bsc::getDerivedFromBase<stmt, unary_expr>(s)->rhs);

        default:
            return "<tag-" + std::to_string((int)s->tag) + ">";
            std::cerr << "AST Node (" << s->tag << ") string not implemented\n";
            break;
        }
    }
}