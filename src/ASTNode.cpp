#include "ASTNode.hpp"

#include <algorithm>
#include <optional>
#include <sstream>

#include "Error.hpp"
#include "ExprEvaluator.hpp"
#include "Type.hpp"
#include "util/assert.hpp"
#include "util/ConstArray.hpp"

using namespace sysy;

StringLiteralExp::StringLiteralExp(Token strcon)
    : Exp(strcon), value(strcon.evaluateStrLiteral()) {
    size_t size = value.size() + 1;
    setType(ArrayType::get(Type::getCharType(), size));
}

DeclRefExp::DeclRefExp(Token identifier, Decl* decl) : Exp(identifier) {
    ASSERT(identifier.type == Token::Type::IDENFR);
    if (decl) setType(decl->getType());
}

std::optional<size_t> VarDecl::getArraySize() {
    if (!isArray()) return std::nullopt;
    ArrayType* arrayType = NOT_NULL(dynamic_cast<ArrayType*>(getType()));
    return arrayType->getSize();
}

void VarDecl::setArray(Exp* arraySize) {
    NOT_NULL(arraySize);

    Type* baseType = getType();

    auto result = ExprConstEvaluator{}(arraySize);
    if (result) {
        auto size = result.getSuccess().Val;
        if (size > 0) {
            setType(ArrayType::get(baseType, size));
            return;
        }
        // 不正确的数组大小
    }
    // 数组大小编译期不可知
}

void VarDecl::setPointer() {
    Type* type = getType();
    type       = PointerType::get(type);
    setType(type);
}

void FuncDecl::EndParams() {
    ConstArray<Type*> paramTypes(paramsLs.size());
    std::transform(paramsLs.begin(), paramsLs.end(), paramTypes.begin(),
                   [](VarDecl* vd) { return vd->getType(); });

    Type* type = getType();  // return type
    type       = FunctionType::get(type, std::move(paramTypes));
    setType(type);
}

FuncCallExp::FuncCallExp(Exp* func)
    : Exp(NOT_NULL(func)->getKeywordToken()), func(func) {
    Type* type = func->getType();
    if (auto* pTy = dynamic_cast<PointerType*>(type)) {
        if (auto* fTy = dynamic_cast<FunctionType*>(pTy->getPointeeType())) {
            setType(fTy->getReturnType());
            return;
        }
    }
    std::stringstream ss;
    ss << "Called object type '" << func->getType()
       << "' is not a function or function pointer";
    reportError(ErrorInfo::Type::TYPECHECK_CALL_NOT_A_FUNCTION,
                func->getKeywordToken(), ss.str());
}

ArrayAccessExp::ArrayAccessExp(Token lbrack, Exp* base, Exp* index)
    : Exp(lbrack), base(NOT_NULL(base)), index(NOT_NULL(index)) {
    // Evaluate type
    if (auto* pty = dynamic_cast<PointerType*>(base->getType())) {
        if (index->getType()->isIntType()) {
            Type* type = pty->getPointeeType();
            setType(type);
        } else {
            std::stringstream ss;
            ss << "Array subscript with type '" << index->getType()
               << "' is not an intege";
            reportError(ErrorInfo::Type ::TYPECHECK_SUBSCRIPT_NOT_INTEGER,
                        lbrack, ss.str());
        }
    } else {
        std::stringstream ss;
        ss << "Subscripted object type '" << base->getType()
           << "' is not a array or poitner";
        reportError(ErrorInfo::Type::TYPECHECK_SUBSCRIPT_VALUE, lbrack,
                    ss.str());
    }
}

BinaryOpExp::BinaryOpExp(Token opToken, Exp* lhs, Exp* rhs)
    : Exp(opToken), lhs(NOT_NULL(lhs)), rhs(NOT_NULL(rhs)) {
    Type* lTy = lhs->getType();
    Type* rTy = rhs->getType();
    if (lTy->isIntType() && rTy->isIntType()) {
        setType(Type::getIntType());
    } else {
        // Default type is ErrorType
        std::stringstream ss;
        ss << "Invalid operands to binary expression('" << lTy << "' and '"
           << rTy << "')";
        reportError(ErrorInfo::Type::TYPECHECK_INVALID_OPERANDS, opToken,
                    ss.str());
    }
}

UnaryOpExp::UnaryOpExp(Token opToken, Exp* expr)
    : Exp(opToken), expr(NOT_NULL(expr)) {
    Type* type = expr->getType();
    if (type->isIntType()) {
        setType(type);
    } else {
        std::stringstream ss;
        ss << "Invalid argument type '" << type
           << "' to unary expression (clang typecheck_unary_expr)";
        reportError(ErrorInfo::Type ::TYPECHECK_UNARY_EXPR, opToken, ss.str());
    }
}
