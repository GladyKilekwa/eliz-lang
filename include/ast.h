#pragma once

#include "Eliz.h"
#include "Loc.h"
#include "Lexer.h"

namespace eliz {
    namespace ast {
        // AST Type representation
        class Type {
        public:
            enum class TypeTag
            {
                Unknown,
                Base,
                Pointer,
                Array,
                Tuple,
                Generic,
                Reference
            };

            TypeTag tag;
            Loc loc;

        public:
            Type() {
                tag = TypeTag::Unknown;
            }

            Type& setLoc(Loc location) {
                loc = location;
                return *this;
            }

            virtual const std::string toString() {
                std::cerr << "Unimplemented Type::toString [" << (int) tag << "]\n";
                exit(1);
            }
        };

        // A base type such as `i32`, `MyStruct`, etc.
        class BaseType : public Type {
        public:
            std::string id;

        public:
            BaseType(std::string identifier = "")
                : id(identifier)
            {
                tag = TypeTag::Base;
            }

            const std::string toString() {
                return id;
            }
        };

        // A pointer to a certain type.
        // e.g. `*i32`, `*Vector<i32>`
        class PointerType : public Type {
        public:
            Type* base;

        public:
            PointerType(Type* base = nullptr) 
                : base(base)
            {
                tag = TypeTag::Pointer;
            }

            const std::string toString() {
                return "*" + base->toString();
            }
        };

        // An array of a specific type of elements.
        // e.g. `[15]double`, `[]u8`
        class ArrayType : public Type {
        public:
            Type* base;
            uint16_t size;

        public:
            ArrayType(Type *base = nullptr, uint32_t array_size = 0)
                : base(base), size(array_size)
            {
                tag = TypeTag::Array;
            }

            const std::string toString() {
                return "[" + (size > 0 ? std::to_string(size) : "") + "]" + base->toString();
            }
        };

        // A tuple of multiple types.
        // e.g. `(i32, double, [10]u8)`
        class TupleType : public Type {
        public:
            std::vector<Type*> bases;

        public:
            TupleType(std::vector<Type*> bases = {})
                : bases(bases)
            {
                tag = TypeTag::Tuple;
            }

            const std::string toString() {
                return "(" +
                        bsc::join<std::string>(
                            bsc::transformTo<Type*, std::string>(bases, [](Type* t) {
                                return t->toString();
                            }
                        ), ", ") +
                       ")";
            }
        };
    

        // A generic type.
        // e.g. `Optional<i32>`, `Pair<String, ID>`
        class GenericType : public Type {
        public:
            BaseType* base;
            std::vector<Type*> parameters;

        public:
            GenericType(BaseType *base = nullptr, std::vector<Type*> generic_params = {})
                : base(base), parameters(generic_params)
            {
                tag = TypeTag::Generic;
            }

            const std::string toString() {
                return base->toString() + "<" + bsc::join<std::string>(
                            bsc::transformTo<Type*, std::string>(parameters, [](Type* t) {
                                return t->toString();
                            }
                        ), ", ") + ">";
            }
        };

        // A reference to a certain type.
        // e.g. `&i32`, `&Vec<double>`
        class RefType : public Type {
        public:
            Type* base;
            
        public:
            RefType(Type *base): base(base) {
                tag = TypeTag::Reference;
            }

            const std::string toString() {
                return "&" + base->toString();
            }
        };

        // AST node representation
        class Stmt {
        public:
            enum StmtNodeKind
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
                SCOPE_ACCESS_EXPR,
                SIZEOF_EXPR,
                NULL_EXPR,
                CHAR_EXPR,
                IF_EXPR,
                
                // Statements
                VAR_DECL_STMT,
                FUNC_DEF_STMT,
                FUNC_DECL_STMT,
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
            } tag;
            Loc loc;

        public:
            Stmt() {
                tag = DEFAULT;
            }

            virtual ~Stmt() {}

            auto& setLoc(Loc location) {
                loc = location;
                return *this;
            }

            virtual void* codegen() {
                TODO;
                std::cerr << "Uimplemented Stmt::codegen() [" << (int) tag << "]\n";
                return nullptr;
            }

            virtual bsc::JSON::Object toJSON() {
                std::cerr << "Unimplemented Stmt::toJSON() [" << (int) tag << "]\n";
                exit(1);
            }
        };

        class Program : public Stmt {
        public:
            std::vector<Stmt *> body;

        public:
            Program() {
                tag = PROGRAM;
            }

            bsc::JSON::Object toJSON() {
                DEBUG << "[AST.h] Begin JSON generation... (" << (int)tag << ")\n";
                bsc::JSON::Object obj;

                DEBUG << "[AST.h] Step 1\n";
                obj.setKey("type", new bsc::JSON::String("ProgramDecl"));

                DEBUG << "[AST.h] Step 2\n";
                auto children = new bsc::JSON::Array();

                DEBUG << "[AST.h] Step 3\n";
                for (auto c : body) {
                    children->insert(new bsc::JSON::Object(c->toJSON()));
                    DEBUG << " - [AST.h] Step 3.5\n";
                }

                DEBUG << "[AST.h] Step 4\n";
                obj.setKey("children", children);

                DEBUG << "[AST.h] End JSON generation. (" << (int)tag << ")\n";
                return obj;
            }
        };

        class Expr : public Stmt {
        public:
            Expr() {
                tag = EXPR;
            }
        };

        class BinaryExpr : public Expr {
        public:
            Expr* lhs = nullptr;
            Expr* rhs = nullptr;
            Token op;

        public:
            BinaryExpr(Expr *lhs, Token op, Expr *rhs)
                : lhs(lhs), op(op), rhs(rhs)
            {
                tag = BINARY_EXPR;
                loc = Loc(
                    lhs->loc.path,
                    lhs->loc.line_start,
                    lhs->loc.col_start,
                    rhs->loc.line_end,
                    rhs->loc.col_end
                );
            }

            BinaryExpr() {
                tag = BINARY_EXPR;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object *obj = new bsc::JSON::Object;
                obj->setKey("type", new bsc::JSON::String("BinaryExpr"));
                obj->setKey("lhs", new bsc::JSON::Object(lhs->toJSON()));
                obj->setKey("operator", new bsc::JSON::String(op.value));
                obj->setKey("rhs", new bsc::JSON::Object(rhs->toJSON()));

                return *obj;
            }
        };

        class UnaryExpr : public Expr {
        public:
            Expr* rhs;
            Token op;

        public:
            UnaryExpr(Expr* rhs, Token op)
                : rhs(rhs), op(op)
            {
                tag = UNARY_EXPR;
            }

            UnaryExpr() {
                tag = UNARY_EXPR;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object *obj = new bsc::JSON::Object;
                obj->setKey("type", new bsc::JSON::String("UnaryExpr"));
                obj->setKey("operator", new bsc::JSON::String(op.value));
                obj->setKey("rhs", new bsc::JSON::Object(rhs->toJSON()));

                return *obj;
            }
        };

        class IdentifierExpr : public Expr {
        public:
            std::string symbol;

        public:
            IdentifierExpr(std::string symbol = "")
                : symbol(symbol)
            {
                tag = IDENTIFIER_EXPR;
            }
            
            bsc::JSON::Object toJSON() {
                bsc::JSON::Object *obj = new bsc::JSON::Object;
                obj->setKey("type", new bsc::JSON::String("IdentifierExpr"));
                obj->setKey("symbol", new bsc::JSON::String(symbol));

                return *obj;
            }
        };

        class NumericLiteralExpr : public Expr {
        public:
            double value;
            bool is_fp; // Is floating point

        public:
            NumericLiteralExpr(double value = 0, bool is_fp = false, Loc location = Loc())
                : value(value), is_fp(is_fp)
            {
                tag = NUMERIC_LITERAL_EXPR;
                loc = location;
            }

            bsc::JSON::Object toJSON() {
                auto obj = new bsc::JSON::Object;
                obj->setKey("type", new bsc::JSON::String("NumericLiteral"));
                obj->setKey("value", new bsc::JSON::Number(value));

                return *obj;
            }
        };

        class StringLiteralExpr : public Expr {
        public:
            std::string value;

        public:
            StringLiteralExpr(std::string value = "", Loc location = Loc())
                : value(value)
            {
                tag = STRING_LITERAL_EXPR;
                loc = location;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object *obj = new bsc::JSON::Object;
                obj->setKey("type", new bsc::JSON::String("StringLiteral"));
                obj->setKey("content", new bsc::JSON::String(value));

                return *obj;
            }
        };

        class BoolLiteralExpr : public Expr {
        public:
            bool value;

        public:
            BoolLiteralExpr(bool value = false, Loc location = Loc())
                : value(value)
            {
                tag = BOOL_LITERAL_EXPR;
                loc = location;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object *obj = new bsc::JSON::Object;
                obj->setKey("type", new bsc::JSON::String("BoolLiteral"));
                obj->setKey("value", new bsc::JSON::String(value ? "true" : "false"));

                return *obj;
            }
        };

        class VarDeclStmt : public Stmt {
        public:
            bool is_constant;
            bool is_global;
            Type* type;
            std::string identifier;
            Expr* value;

        public:
            VarDeclStmt(
                bool is_constant = false,
                bool is_global = false,
                Type* type = nullptr,
                std::string identifier = "<unnamed>",
                Expr* value = nullptr
            )
                : is_constant(is_constant),
                  is_global(is_global),
                  type(type),
                  identifier(identifier),
                  value(value)
            {
                tag = VAR_DECL_STMT;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("VarDecl"));
                obj.setKey("const", new bsc::JSON::Boolean(is_constant));
                obj.setKey("global", new bsc::JSON::Boolean(is_global));
                obj.setKey("name", new bsc::JSON::String(identifier));
                obj.setKey("var-type", new bsc::JSON::String(type ? type->toString() : "<unknown>"));

                if (value)
                    obj.setKey("value", new bsc::JSON::Object(value->toJSON()));
                else
                    obj.setKey("value", new bsc::JSON::String("<unknown>"));

                return obj;
            }
        };

        class FuncDeclStmt : public Stmt {
        public:
            IdentifierExpr* name = nullptr;
            std::map<IdentifierExpr*, Type*> parameters;
            Type* return_type = nullptr;
            bool is_variadic;

        public:
            FuncDeclStmt(
                IdentifierExpr* name = nullptr,
                std::map<IdentifierExpr*, Type*> parameters = {},
                Type* return_type = nullptr,
                bool is_variadic = false
            ): name(name),
               parameters(parameters),
               return_type(return_type),
               is_variadic(is_variadic)
            {
                tag = FUNC_DECL_STMT;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;

                obj.setKey("type", new bsc::JSON::String("FuncDecl"));
                obj.setKey("name", new bsc::JSON::String(name->symbol));
                obj.setKey("variadic", new bsc::JSON::Boolean(is_variadic));
                obj.setKey("return-type", new bsc::JSON::String(return_type ? return_type->toString() : "<unknown>"));
                auto params = new bsc::JSON::Array;

                for (auto p: parameters) {
                    params->insert(new bsc::JSON::String(p.first->symbol));
                }

                obj.setKey("parameters", params);

                return obj;
            }
        };

        class FuncDefStmt : public Stmt {
        public:
            FuncDeclStmt* proto;
            std::vector<Stmt*> body;

        public:
            FuncDefStmt(
                FuncDeclStmt* proto = nullptr,
                std::vector<Stmt*> body = {}
            ): proto(proto), body(body)
            {
                tag = FUNC_DEF_STMT;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;

                obj.setKey("type", new bsc::JSON::String("FuncDef"));
                obj.setKey("proto", new bsc::JSON::Object(proto->toJSON()));
                
                auto content = new bsc::JSON::Array;

                for (auto s: body) {
                    content->insert(new bsc::JSON::Object(s->toJSON()));
                }

                obj.setKey("body", content);

                return obj;
            }
        };

        class AssignExpr : public BinaryExpr {
        public:
            // Equivalent to `lhs`
            Expr* assigne = lhs;
            // Equivalent to `rhs`
            Expr* value = rhs;
            Token &op = op;

        public:
            AssignExpr(Expr* assigne = nullptr, Token op = Token(), Expr* value = nullptr)
                : assigne(assigne),
                  value(value),
                  op(op)
            {
                tag = ASSIGN_EXPR;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("AssignExpr"));
                obj.setKey("assigne", new bsc::JSON::Object(assigne->toJSON()));
                obj.setKey("value", new bsc::JSON::Object(value->toJSON()));

                return obj;
            }
        };

        class CallExpr : public Expr {
        public:
            Expr* caller = nullptr;
            std::vector<Type*> generic_args;
            std::vector<Expr*> args;

        public:
            CallExpr(Expr* _caller = nullptr, std::vector<Type*> _generic_args = {}, std::vector<Expr*> _args = {})
                : caller(_caller),
                  args(_args),
                  generic_args(_generic_args)
            {
                tag = CALL_EXPR;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("CallExpr"));
                obj.setKey("caller", new bsc::JSON::Object(caller->toJSON()));

                bsc::JSON::Array* arguments = new bsc::JSON::Array;
                for (auto a: args) {
                    arguments->insert(new bsc::JSON::Object(a->toJSON()));
                }

                obj.setKey("args", arguments);

                return obj;   
            }
        };

        class MemberExpr : public Expr {
        public:
            Expr *object = nullptr;
            Expr *prop = nullptr;

        public:
            MemberExpr(Expr *object = nullptr, Expr *prop = nullptr)
                : object(object), prop(prop)
            {
                tag = MEMBER_EXPR;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("MemberExpr"));
                obj.setKey("object", new bsc::JSON::Object(object->toJSON()));
                obj.setKey("property", new bsc::JSON::Object(prop->toJSON()));

                return obj;
            }
        };

        class ReturnStmt : public Stmt {
        public:
            Expr* value = nullptr;

        public:
            ReturnStmt(Expr* value = nullptr)
                : value(value)
            {
                tag = RETURN_STMT;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("ReturnStmt"));

                if (value)
                    obj.setKey("value", new bsc::JSON::Object(value->toJSON()));
                else
                    obj.setKey("value", new bsc::JSON::String("<none>"));

                return obj;
            }
        };

        class IfStmt : public Stmt {
        public:
            Expr* condition = nullptr;
            Stmt* body = nullptr;
            Stmt* else_body = nullptr;

            IfStmt(Expr *condition = nullptr, Stmt *body = nullptr, Stmt *else_body = nullptr)
                : condition(condition), body(body), else_body(else_body)
            {
                tag = IF_STMT;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("IfStmt"));
                obj.setKey("condition", new bsc::JSON::Object(condition->toJSON()));
                obj.setKey("body", new bsc::JSON::Object(body->toJSON()));
                obj.setKey("else-body", new bsc::JSON::Object(else_body->toJSON()));

                return obj;
            }
        };

        class StructDeclStmt : public Stmt {
        public:
            std::string name;
            std::vector<std::string> generic_params;
            std::vector<std::pair<std::string, Type*>> fields;
            bool is_opaque;

        public:
            StructDeclStmt(std::string name, std::vector<std::pair<std::string, Type*>> fields = {}, std::vector<std::string> generic_params = {}, bool is_opaque = false)
                : name(name),
                  fields(fields),
                  generic_params(generic_params),
                  is_opaque(is_opaque)
            {
                tag = STRUCT_DECL_STMT;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("StructDeclStmt"));
                obj.setKey("opaque", new bsc::JSON::Boolean(is_opaque));
                obj.setKey("generic-parameters", new bsc::JSON::Array(
                    bsc::transformTo<std::string, bsc::JSON::JSONValue*> (generic_params, [](std::string p) {
                        return new bsc::JSON::String(p);
                    })
                ));
                
                auto members = new bsc::JSON::Array;
                for (auto f: fields) {
                    members->insert(new bsc::JSON::String(f.first));
                }
                obj.setKey("fields", members);

                return obj;
            }
        };

        class WhileStmt : public Stmt {
        public:
            Expr* condition = nullptr;
            Stmt* body = nullptr;

        public:
            WhileStmt(Expr *condition = nullptr, Stmt *body = nullptr)
                : condition(condition), body(body)
            {
                tag = WHILE_STMT;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("WhileStmt"));
                obj.setKey("condition", new bsc::JSON::Object(condition->toJSON()));
                obj.setKey("body", new bsc::JSON::Object(body->toJSON()));

                return obj;
            }
        };

        class InitListExpr : public Expr {
        public:
            std::vector<Expr*> values;

        public:
            InitListExpr(std::vector<Expr *> values)
                : values(values)
            {
                tag = INIT_LIST_EXPR;
            }

            InitListExpr(std::initializer_list<Expr *> valuesList) {
                for (Expr *e : valuesList) {
                    values.push_back(e);
                }
                tag = INIT_LIST_EXPR;
            }

            InitListExpr() {
                tag = INIT_LIST_EXPR;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("InitListExpr"));
                obj.setKey("values", new bsc::JSON::Array(
                    bsc::transformTo<Expr*, bsc::JSON::JSONValue*> (values, [](Expr* e) {
                        return new bsc::JSON::Object(e->toJSON());
                    })
                ));

                return obj;
            }
        };

        class SubscriptExpr : public Expr {
        public:
            Expr* object = nullptr;
            Expr* index = nullptr;

        public:
            SubscriptExpr(Expr* object = nullptr, Expr* index = nullptr)
                : object(object), index(index)
            {
                tag = SUBSCRIPT_EXPR;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("SubscriptExpr"));
                obj.setKey("object", new bsc::JSON::Object(object->toJSON()));
                obj.setKey("index", new bsc::JSON::Object(index->toJSON()));

                return obj;
            }
        };

        class ImportStmt : public Stmt {
        public:
            bool local = false;
            fs::path path;

        public:
            ImportStmt(fs::path path = "", bool local = false)
                : path(path)
            {
                tag = IMPORT_STMT;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("ImportStmt"));
                obj.setKey("path", new bsc::JSON::String(path.string()));
                obj.setKey("local", new bsc::JSON::Boolean(local));

                return obj;
            }
        };

        class ScopeAccessExpr : public BinaryExpr {
        public:
            ScopeAccessExpr(Expr* _lhs = nullptr, Expr* _rhs = nullptr, Token _op = Token(TokenType::Operator, "::", "SCOPE")) {
                tag = SCOPE_ACCESS_EXPR;

                lhs = _lhs;
                rhs = _rhs;
                op = _op;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("ScopeAccessExpr"));
                obj.setKey("lhs", new bsc::JSON::Object(lhs->toJSON()));
                obj.setKey("rhs", new bsc::JSON::Object(rhs->toJSON()));

                return obj;
            }
        };

        class BlockStmt : public Stmt {
        public:
            std::vector<Stmt*> body;
            BlockStmt(std::vector<Stmt*> body = {})
                : body(body)
            {
                tag = BLOCK_STMT;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("BlockStmt"));
                obj.setKey("body", new bsc::JSON::Array(
                    bsc::transformTo<Stmt*, bsc::JSON::JSONValue*> (body, [](Stmt* s) {
                        return new bsc::JSON::Object(s->toJSON());
                    })
                ));

                return obj;
            }
        };

        class ContinueStmt : public Stmt {
        public:
            ContinueStmt(Loc location = Loc()) {
                tag = CONTINUE_STMT;
                loc = location;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("ContinueStmt"));

                return obj;
            }
        };

        class BreakStmt : public Stmt {
        public:
            BreakStmt(Loc location = Loc()) {
                tag = BREAK_STMT;
                loc = location;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("BreakStmt"));

                return obj;
            }
        };

        class SizeofExpr : public Expr {
        public:
            Type* ty = nullptr;

        public:
            SizeofExpr(Type *ty = nullptr, Loc location = Loc()): ty(ty) {
                tag = SIZEOF_EXPR;
                loc = location;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("SizeofExpr"));
                obj.setKey("value", new bsc::JSON::String(ty->toString()));

                return obj;
            }
        };


        // class StructLiteralExpr : public Expr {
        // public:
        //     Type* struct_type;
        //     std::map<std::string, Expr*> fields;
        //     bool is_unnamed = false;

        //     StructLiteralExpr(Type* Type, std::map<std::string, Expr *> Fields, bool isUnnamed = false, bool isCast = false, bool isConst = false, NodePos pos = NodePos())
        //         : struct_type(Type), fields(Fields), is_unnamed(isUnnamed), is_cast(isCast), is_const(isConst)
        //     {
        //         tag = STRUCT_LITERAL_EXPR;
        //         position = pos;
        //     }

        //     StructLiteralExpr(NodePos pos = NodePos())
        //     {
        //         tag = STRUCT_LITERAL_EXPR;
        //         position = pos;
        //     }

        //     llvm::Value *codegen(CodegenContext);
        //     // bsc::JSON::Object toJSON();
        // };

        class NullExpr : public Expr {
        public:
            NullExpr(Loc location = Loc()) {
                tag = NULL_EXPR;
                loc = location;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("NullExpr"));

                return obj;
            }
        };

        class CharExpr : public Expr {
        public:
            char value;

        public:
            CharExpr(char value = '\0') : value(value) {
                tag = CHAR_EXPR;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("CharExpr"));
                obj.setKey("char", new bsc::JSON::String(std::string(1, value)));

                return obj;
            }
        };

        class IfExpr : public Expr {
        public:
            Expr *condition;
            Expr *then_val;
            Expr *else_val;

        public:
            IfExpr(Expr* condition = nullptr, Expr* then_value = nullptr, Expr* else_value = nullptr)
                : condition(condition), then_val(then_value), else_val(else_value)
            {
                tag = IF_EXPR;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("IfExpr"));
                obj.setKey("condition", new bsc::JSON::Object(condition->toJSON()));
                obj.setKey("value", new bsc::JSON::Object(then_val->toJSON()));
                obj.setKey("else-value", new bsc::JSON::Object(else_val->toJSON()));

                return obj;
            }
        };

        class ModuleDeclStmt : public Stmt {
        public:
            IdentifierExpr *module_name;

        public:
            ModuleDeclStmt(IdentifierExpr *ModuleName = nullptr)
                : module_name(ModuleName)
            {
                tag = MODULE_DECL;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("ModuleDeclStmt"));
                obj.setKey("id", new bsc::JSON::Object(module_name->toJSON()));

                return obj;
            }
        };

        class DeferStmt : public Stmt {
        public:
            Stmt* body;

        public:
            DeferStmt(Stmt *body = nullptr)
                : body(body)
            {
                tag = DEFER_STMT;
            }

            bsc::JSON::Object toJSON() {
                bsc::JSON::Object obj;
                obj.setKey("type", new bsc::JSON::String("DeferStmt"));
                obj.setKey("body", new bsc::JSON::Object(body->toJSON()));

                return obj;
            }
        };
    }

    // List of statements that does not end with a semicolon
    static const std::vector<ast::Stmt::StmtNodeKind> TerminatorLessStatements {
        ast::Stmt::FUNC_DEF_STMT,
        ast::Stmt::IF_STMT,
        ast::Stmt::BLOCK_STMT,
        ast::Stmt::WHILE_STMT
    };
}