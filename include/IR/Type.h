#pragma once

#include <string>
#include <vector>
#include <map>

#include "../Eliz.h"

namespace eliz {
    namespace ir {

        enum class IRTypeID {
            Undefined = 0,
            Void,      // i.e: void
            Primitive, // i.e: i32, bool, double
            Pointer,   // i.e: *i32, **i8
            Struct,    // i.e: App, Parser, Vector<T>
            Function   // i.e: fn(i32, i32) -> bool
        };
        
        class IRType {
        protected:
            IRTypeID _type_id = IRTypeID::Undefined;

        public:
            IRType() {}
            virtual ~IRType() {}

            inline IRTypeID getTypeID() const {
                return _type_id;
            }

            virtual inline std::string toString() {
                return "<type>";
            }

            IRType& print(std::ostream& outbuf) {
                outbuf << "[" << toString() << ']\n';
                return *this;
            }
        };
        
        class IRVoidType: public IRType {
        public:
            IRVoidType() {
                _type_id = IRTypeID::Void;
            }

            std::string toString() override {
                return "void";
            }
        };

        enum class IRPrimitiveTypeID {
            Undefined = 0,
            Integer,
            Boolean,
            Double
        };

        class IRPrimitiveType: public IRType {
        protected:
            IRPrimitiveTypeID _primitive_id = IRPrimitiveTypeID::Undefined;

        public:
            IRPrimitiveType() { _type_id = IRTypeID::Primitive; }

            inline IRPrimitiveTypeID getPrimitiveID() {
                return _primitive_id;
            }

            virtual inline std::string toString() const {
                return "<primitive>";
            }
        };

        class IRIntegerType: public IRPrimitiveType {
        protected:
            uint8_t _bits = 32;
            bool _signed = true;

        public:
            IRIntegerType() {
                _type_id = IRTypeID::Primitive;
                _primitive_id = IRPrimitiveTypeID::Integer;
            }

            // If `signed_` is true, set the type to signed integer
            // otherwise set the type to unsigned integer 
            IRIntegerType& setSigned(bool signed_ = true) {
                _signed = signed_;
                return *this;
            }
            
            bool isSigned() {
                return _signed;
            }

            IRIntegerType& setSize(uint8_t sizeInBits) {
                _bits = sizeInBits;
                return *this;
            }
            // Return the size in bits
            inline const uint8_t getSize() {
                return _bits;
            } 

            // Return the size in bytes
            inline const uint8_t getSizeInBytes() {
                return _bits / 8;
            }

            std::string toString() override {
                return (_signed ? "i" : "u") + std::to_string(_bits);
            }
        };

        class IRPointerType: public IRType {
        protected:
            IRType* _element_ty = nullptr;

        public:
            IRPointerType() { _type_id = IRTypeID::Pointer; }

            inline IRType* getElementType() {
                return _element_ty;
            }

            IRPointerType& setElementType(IRType* ty) {
                _element_ty = ty;
                return *this;
            }

            std::string toString() override {
                return "*" + _element_ty->toString();
            }
        };

        class IRStructType: public IRType {
        protected:
            std::string _struct_name;
            std::map<std::string, IRType*> _fields;

        public:
            IRStructType() { _type_id = IRTypeID::Struct; }

            inline std::string getStructName() {
                return _struct_name;
            }

            const IRStructType& setStructName(std::string new_name) {
                _struct_name = new_name;
                return *this;
            }

            const IRStructType& addStructField(std::string field_name, IRType* field_type) {
                _fields.insert({ field_name, field_type });
                return *this;
            }

            const IRStructType& setStructFields(std::map<std::string, IRType*> fields) {
                _fields = fields;
                return *this;
            }

            std::string toString() override {
                return _struct_name;
            }
         };

        class IRFunctionType: public IRType {
        protected:
            IRType* _return_ty = nullptr;
            std::vector<IRType*> _param_ty;

        public:
            IRFunctionType(
                IRType* return_type = nullptr,
                std::vector<IRType*> parameters_type = {}
            ): _return_ty(return_type),
               _param_ty(parameters_type)
            {
                _type_id = IRTypeID::Function;
            }

            inline IRType* getReturnTy() {
                return _return_ty;
            }

            inline std::vector<IRType*>& getParamTy() {
                return _param_ty;
            }

            const IRFunctionType& setReturnTy(IRType* type) {
                _return_ty = type;
                return *this;
            }

            const IRFunctionType& addParameterTy(IRType* type) {
                _param_ty.push_back(type);
                return *this;
            }

            const IRFunctionType& setParameterTy(std::vector<IRType*>& params) {
                _param_ty = params;
                return *this;
            }

            std::string toString() override {
                std::stringstream ss;

                ss << "(";

                int i = 0;

                for (auto param: _param_ty) {
                    ss << param->toString() << (i < _param_ty.size() - 1 ? ", " : "");
                    i++;
                }

                ss << ") -> " << _return_ty->toString();

                return ss.str();
            }
        };
    }
}