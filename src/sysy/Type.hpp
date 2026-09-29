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
class Type;

/// Qualified type
class QualType {
    enum Qualifiers : uintptr_t {
        None     = 0,
        Const    = 1 << 0,  // const qualifier store in lowest bit
        QualMask = 1 << 0,
        PtrMask  = ~QualMask
    };

   public:
    QualType() : value(0) {}

    QualType(Type* type) {
        value = reinterpret_cast<std::uintptr_t>(type);
        ASSERT_WITH((value & QualMask) == 0,
                    "Type pointer is not properly aligned!");
    }

    QualType(const QualType& other)            = default;
    QualType& operator=(const QualType& other) = default;

    Type* getType() const { return reinterpret_cast<Type*>(value & PtrMask); }
    bool  isConstQualified() const { return (value & Const) != 0; }

    /// Return a new QualType that remove all qualifiers
    QualType getUnqualifiedType() const {
        QualType type = *this;
        type.removeConst();
        return type;
    }
    /// Return a new QualType with const qualifier
    QualType withConst() const {
        QualType type = *this;
        type.addConst();
        return type;
    }

    void addConst() { value |= Const; }
    void removeConst() { value &= ~Const; }

    Type* operator->() const { return getType(); }
    Type& operator*() const { return *getType(); }

    bool operator==(QualType other) const { return value == other.value; }
    bool operator!=(QualType other) const { return value != other.value; }

    bool isNull() const { return getType() == nullptr; }

   private:
    friend struct std::hash<QualType>;

    std::uintptr_t value;
};
}  // namespace sysy

template <>
struct std::hash<sysy::QualType> {
    std::size_t operator()(sysy::QualType type) const {
        return static_cast<size_t>(type.value);
    }
};

namespace sysy {
/// Types are immutable once created
class alignas(8) Type {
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
    // Types are constant once allocated
    const QualType pointeeType;

    PointerType(QualType baseType) : pointeeType(baseType) {}

   public:
    static PointerType* get(QualType baseType);

    QualType getPointeeType() const { return pointeeType; }

    ir::PointerType* toIr(ir::IRBuilder& builder) const override;
};

class ArrayType : public Type {
    const QualType    baseType;
    const std::size_t size;

    ArrayType(QualType baseType, std::size_t size)
        : baseType(baseType), size(size) {}

   public:
    static ArrayType* get(QualType baseType, std::size_t size);

    QualType    getBaseType() const { return baseType; }
    std::size_t getSize() const { return size; }

    PointerType* decayToPointerType() const {
        return PointerType::get(getBaseType());
    }

    ir::ArrayType* toIr(ir::IRBuilder& builder) const override;
};

class FunctionType : public Type {
    const QualType             returnType;
    const ConstArray<QualType> paramTypes;

    FunctionType(QualType returnType, ConstArray<QualType> paramTypes)
        : returnType(returnType), paramTypes(std::move(paramTypes)) {}

   public:
    static FunctionType* get(QualType                     returnType,
                             const std::vector<QualType>& paramTypes);
    static FunctionType* get(QualType             returnType,
                             ConstArray<QualType> paramTypes);

    QualType getReturnType() const { return returnType; }
    QualType getParamType(std::size_t i) const { return paramTypes[i]; }

    using param_iterator = QualType*;
    using param_range    = iterator_range<param_iterator>;
    param_iterator params_begin() const { return paramTypes.begin(); }
    param_iterator params_end() const { return paramTypes.end(); }
    param_range    params() const { return {paramTypes}; }

    ir::FunctionType* toIr(ir::IRBuilder& builder) const override;
};

std::ostream& operator<<(std::ostream&, Type*);
std::ostream& operator<<(std::ostream&, QualType);
}  // namespace sysy
