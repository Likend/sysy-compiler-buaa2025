#include "Type.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <functional>
#include <iterator>
#include <memory>
#include <ostream>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "ir/IRBuilder.hpp"
#include "ir/LLVMContext.hpp"
#include "ir/Type.hpp"
#include "util/assert.hpp"
#include "util/ConstArray.hpp"
#include "util/Delimeter.hpp"

using namespace sysy;
using std::size_t;

Type* Type::getVoidType() {
    static Type type{};
    return &type;
}

Type* Type::getCharType() {
    static Type type{};
    return &type;
}

Type* Type::getIntType() {
    static Type type{};
    return &type;
}

Type* Type::getErrorType() {
    static Type type{};
    return &type;
}

bool Type::isArrayType() const {
    return dynamic_cast<const ArrayType*>(this) != nullptr;
}

bool Type::isFunctionType() const {
    return dynamic_cast<const FunctionType*>(this) != nullptr;
}

bool Type::isPointerType() const {
    return dynamic_cast<const PointerType*>(this) != nullptr;
}

PointerType* PointerType::get(QualType baseType) {
    static std::unordered_map<QualType, std::unique_ptr<PointerType>> map;
    auto& it = map[baseType];
    if (!it.get()) {
        it = std::unique_ptr<PointerType>(new PointerType{baseType});
    }
    return it.get();
}

template <typename U, typename V>
struct std::hash<std::tuple<U, V>> {
    size_t operator()(const std::tuple<U, V>& t) const {
        return (std::hash<U>{}(std::get<0>(t)) << 16) |
               std::hash<V>{}(std::get<1>(t));
    }
};

ArrayType* ArrayType::get(QualType baseType, size_t size) {
    static std::unordered_map<std::tuple<QualType, size_t>,
                              std::unique_ptr<ArrayType>>
          map;
    auto& it = map[std::make_tuple(baseType, size)];
    if (!it.get()) {
        it = std::unique_ptr<ArrayType>(new ArrayType{baseType, size});
    }
    return it.get();
}

using TypeArray = ConstArray<QualType>;

template <>
struct std::hash<TypeArray> {
    size_t operator()(const TypeArray& v) const {
        size_t ret = 1;
        for (QualType item : v) {
            ret = (ret << 1) + std::hash<QualType>{}(item);
        }
        return ret;
    }
};

FunctionType* FunctionType::get(QualType                     returnType,
                                const std::vector<QualType>& paramTypes) {
    return get(returnType, TypeArray(paramTypes.begin(), paramTypes.end()));
}

FunctionType* FunctionType::get(QualType             returnType,
                                ConstArray<QualType> paramTypes) {
    static std::unordered_map<TypeArray, std::unique_ptr<FunctionType>> map;
    TypeArray query(paramTypes.size() + 1);
    query[0] = returnType;
    std::copy(paramTypes.begin(), paramTypes.end(), &query[1]);
    auto& it = map[query];
    if (!it.get()) {
        it = std::unique_ptr<FunctionType>(
            new FunctionType(returnType, std::move(paramTypes)));
    }
    return it.get();
}

ir::Type* Type::toIr(ir::IRBuilder& builder) const {
    if (this == Type::getVoidType()) {
        return builder.getVoidTy();
    } else if (this == Type::getCharType()) {
        return builder.getInt8Ty();
    } else if (this == Type::getIntType()) {
        return builder.getInt32Ty();
    } else {
        UNREACHABLE();
    }
}

ir::PointerType* PointerType::toIr(ir::IRBuilder& builder) const {
    return builder.getPtrTy();
}

ir::ArrayType* ArrayType::toIr(ir::IRBuilder& builder) const {
    return ir::ArrayType::get(getBaseType()->toIr(builder), getSize());
}

ir::FunctionType* FunctionType::toIr(ir::IRBuilder& builder) const {
    std::vector<ir::Type*> params;
    std::transform(params_begin(), params_end(), std::back_inserter(params),
                   [&builder](QualType type) { return type->toIr(builder); });
    return ir::FunctionType::get(getReturnType()->toIr(builder), params, false);
}

std::ostream& sysy::operator<<(std::ostream& os, Type* type) {
    NOT_NULL(type);
    if (type->isIntType()) {
        os << "int";
    } else if (type->isCharType()) {
        os << "char";
    } else if (type->isVoidType()) {
        os << "void";
    } else if (type->isErrorType()) {
        os << "!!!ErrorType!!!";
    } else if (type->isPointerType()) {
        auto* pTy = dynamic_cast<PointerType*>(type);
        os << pTy->getPointeeType() << '*';
    } else if (type->isArrayType()) {
        auto* aTy = dynamic_cast<ArrayType*>(type);
        os << aTy->getBaseType() << '[' << aTy->getSize() << ']';
    } else if (type->isFunctionType()) {
        auto* fTy = dynamic_cast<FunctionType*>(type);
        os << fTy->getReturnType() << '(';
        Delimeter deli{", "};
        for (QualType paramTy : fTy->params()) {
            os << deli() << paramTy;
        }
        os << ')';
    } else {
        UNREACHABLE();
    }
    return os;
}

std::ostream& sysy::operator<<(std::ostream& os, QualType type) {
    os << type.getType();
    if (type.isConstQualified()) {
        os << " const";
    }
    return os;
}
