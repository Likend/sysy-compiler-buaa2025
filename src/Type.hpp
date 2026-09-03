#pragma once

#include <cstddef>
#include <ostream>
#include <vector>

#include "ir/Type.hpp"
#include "util/assert.hpp"
#include "util/ConstArray.hpp"
#include "util/iterator_range.hpp"

namespace ir {
class IRBuilder;
class LLVMContext;
}  // namespace ir

namespace sysy {
class Type {
   public:
    virtual ~Type() = default;

    bool isIntType() const { return this == Type::getIntType(); }
    bool isCharType() const { return this == Type::getCharType(); }
    bool isVoidType() const { return this == Type::getVoidType(); }
    bool isErrorType() const { return this == Type::getErrorType(); }
    bool isArrayType() const;
    bool isPointerType() const;
    bool isFunctionType() const;

    static Type* getVoidType();
    static Type* getCharType();
    static Type* getIntType();
    static Type* getErrorType();

    virtual ir::Type* toIr(ir::IRBuilder& builder) const;
};

class PointerType : public Type {
    Type* pointeeType;

    PointerType(Type* baseType) : pointeeType(NOT_NULL(baseType)) {}

   public:
    static PointerType* get(Type* baseType);

    Type* getPointeeType() const { return pointeeType; }

    ir::PointerType* toIr(ir::IRBuilder& builder) const override;
};

class ArrayType : public Type {
    Type*  baseType;
    size_t size;

    ArrayType(Type* baseType, size_t size) : baseType(baseType), size(size) {}

   public:
    static ArrayType* get(Type* baseType, size_t size);

    Type*  getBaseType() const { return baseType; }
    size_t getSize() const { return size; }

    PointerType* decayToPointerType() const {
        return PointerType::get(getBaseType());
    }

    ir::ArrayType* toIr(ir::IRBuilder& builder) const override;
};

class FunctionType : public Type {
    Type*             returnType;
    ConstArray<Type*> paramTypes;

    FunctionType(Type* returnType, ConstArray<Type*> paramTypes)
        : returnType(returnType), paramTypes(std::move(paramTypes)) {}

   public:
    static FunctionType* get(Type*                     returnType,
                             const std::vector<Type*>& paramTypes);
    static FunctionType* get(Type* returnType, ConstArray<Type*> paramTypes);

    Type* getReturnType() const { return returnType; }
    Type* getParamType(size_t i) const { return paramTypes[i]; }

    using param_iterator = Type**;
    using param_range    = iterator_range<param_iterator>;
    param_iterator params_begin() const { return paramTypes.begin(); }
    param_iterator params_end() const { return paramTypes.end(); }
    param_range    params() const { return {paramTypes}; }

    ir::FunctionType* toIr(ir::IRBuilder& builder) const override;
};

std::ostream& operator<<(std::ostream&, Type*);
}  // namespace sysy
