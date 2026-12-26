#include "ASTNode.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <sstream>
#include <unordered_set>

#include "sysy/Error.hpp"
#include "sysy/ExprEvaluator.hpp"
#include "sysy/Token.hpp"
#include "sysy/Type.hpp"
#include "util/assert.hpp"
#include "util/ConstArray.hpp"

using namespace sysy;

using std::size_t;

StringLiteralExpr::StringLiteralExpr(Token keyword, std::string value)
    : Expr(keyword), value(std::move(value)) {
    size_t size = this->value.size() + 1;
    setQualType(ArrayType::get(Type::getCharType(), size));
}

DeclRefExpr::DeclRefExpr(Token identifier, Decl* decl) : Expr(identifier) {
    ASSERT(identifier.getInferType() == Token::Type::IDENFR ||
           identifier.getInferType() == Token::Type::PRINTFTK);
    LinkDecl(decl);
}

void DeclRefExpr::LinkDecl(Decl* decl) {
    this->decl = decl;
    if (decl) setQualType(decl->getQualType());
}

std::optional<size_t> VarDecl::getArraySize() {
    if (!isArray()) return std::nullopt;
    ArrayType* arrayType = NOT_NULL(dynamic_cast<ArrayType*>(getType()));
    return arrayType->getSize();
}

StringLiteralExpr* VarDecl::castToStringLiteralExpr() const {
    if (isArray() && init_size() == 1) {
        auto* stringLiteralExpr = dynamic_cast<StringLiteralExpr*>(inits()[0]);
        return stringLiteralExpr;
    }
    return nullptr;
}

void VarDecl::setArray(Expr* arraySize) {
    NOT_NULL(arraySize);

    QualType baseType = getQualType();

    auto result = ExprConstEvaluator{}(arraySize);
    if (result) {
        auto size = result.getSuccess().Val;
        if (size > 0) {
            setQualType(ArrayType::get(baseType, size));
            return;
        }
        // TODO error 不正确的数组大小
    }
    // TODO error 数组大小编译期不可知
}

void VarDecl::setPointer() {
    QualType type = getQualType();
    type          = PointerType::get(type);
    setQualType(type);
}

void FuncDecl::EndParams() {
    ConstArray<QualType> paramTypes(paramsLs.size());
    std::transform(paramsLs.begin(), paramsLs.end(), paramTypes.begin(),
                   [](VarDecl* vd) { return vd->getQualType(); });

    QualType type = Decl::getQualType();  // return type
    type          = FunctionType::get(type, std::move(paramTypes));
    setQualType(type);
}

FuncCallExpr::FuncCallExpr(Expr* func)
    : Expr(NOT_NULL(func)->getKeywordToken()), func(func) {
    QualType type = func->getQualType();
    if (auto* pTy = dynamic_cast<PointerType*>(type.getType())) {
        if (auto* fTy =
                dynamic_cast<FunctionType*>(pTy->getPointeeType().getType())) {
            setQualType(fTy->getReturnType().getUnqualifiedType());
            return;
        }
    }
    std::stringstream ss;
    ss << "Called object type '" << type
       << "' is not a function or function pointer";
    reportError(ErrorInfo::Type::TYPECHECK_CALL_NOT_A_FUNCTION,
                func->getKeywordToken(), ss.str());
}

void FuncCallExpr::EndParams() {
    auto* funcType     = NOT_NULL(dynamic_cast<PointerType*>(func->getType()));
    auto* functionType = NOT_NULL(
        dynamic_cast<FunctionType*>(funcType->getPointeeType().getType()));

    size_t expected = 0;
    for ([[maybe_unused]] QualType param : functionType->params()) ++expected;

    if (expected != paramsLs.size()) {
        std::stringstream ss;
        ss << "Function expects " << expected << " arguments, but "
           << paramsLs.size() << " arguments provided";
        reportError(ErrorInfo::Type::FUNC_ARG_COUNT_MISMATCH,
                    func->getKeywordToken(), ss.str());
        return;
    }

    size_t index = 0;
    for (auto* param : paramsLs) {
        Type* expectedType = functionType->getParamType(index).getType();
        Type* actualType   = param->getType();

        auto* expectedPointerType = dynamic_cast<PointerType*>(expectedType);
        auto* actualPointerType   = dynamic_cast<PointerType*>(actualType);
        if (expectedPointerType && actualPointerType &&
            expectedPointerType->getPointeeType().getType() ==
                actualPointerType->getPointeeType().getType()) {
            // Relax const pointer type checking in function calls
            // pass
        } else if (expectedType != actualType) {
            std::stringstream ss;
            ss << "Argument " << index + 1 << " has type '" << actualType
               << "', but parameter has type '" << expectedType << "'";
            reportError(ErrorInfo::Type::TYPECHECK_ARGS_INCOMPATIBLE,
                        param->getKeywordToken(), ss.str());
        }
        ++index;
    }
}

ArrayAccessExpr::ArrayAccessExpr(Token lbrack, Expr* base, Expr* index)
    : Expr(lbrack), base(NOT_NULL(base)), index(NOT_NULL(index)) {
    // Evaluate type
    if (auto* pty = dynamic_cast<PointerType*>(base->getType())) {
        if (index->getQualType()->isIntType()) {
            QualType type = pty->getPointeeType();
            setQualType(type);
        } else {
            std::stringstream ss;
            ss << "Array subscript with type '" << index->getQualType()
               << "' is not an intege";
            reportError(ErrorInfo::Type::TYPECHECK_SUBSCRIPT_NOT_INTEGER,
                        lbrack, ss.str());
        }
    } else {
        std::stringstream ss;
        ss << "Subscripted object type '" << base->getQualType()
           << "' is not a array or poitner";
        reportError(ErrorInfo::Type::TYPECHECK_SUBSCRIPT_VALUE, lbrack,
                    ss.str());
    }
}

BinaryOpExpr::BinaryOpExpr(Token opToken, Expr* lhs, Expr* rhs)
    : Expr(opToken), lhs(NOT_NULL(lhs)), rhs(NOT_NULL(rhs)) {
    QualType lTy      = lhs->getQualType();
    QualType rTy      = rhs->getQualType();
    QualType exprType = getQualType();  // Default type is ErrorType
    if (lTy->isIntType() && rTy->isIntType()) {
        exprType = Type::getIntType();
    } else if (lTy->isCharType() && rTy->isCharType()) {
        exprType = Type::getCharType();
    } else if (!lTy->isErrorType() && !rTy->isErrorType()) {
        // Report type error, but we need to suppress warning on ErrorType,
        // which should have been reported.
        std::stringstream ss;
        ss << "Invalid operands to binary expression('" << lTy << "' and '"
           << rTy << "')";
        reportError(ErrorInfo::Type::TYPECHECK_INVALID_OPERANDS, opToken,
                    ss.str());
    }

    if (getOperator() == Op::ASSIGN) {
        if (lTy.isConstQualified()) {
            reportError(ErrorInfo::Type::CONST_ASSIGNMENT, opToken,
                        "Cannot assign to a const value");
        }
    }

    switch (getOperator()) {
        // Set IntType to bool operations
        case Op::LSS:
        case Op::LEQ:
        case Op::GRE:
        case Op::GEQ:
        case Op::EQL:
        case Op::NEQ:
        case Op::AND:
        case Op::OR:
            setQualType(Type::getIntType());
            break;
        default:
            setQualType(exprType);
            break;
    }
}

UnaryOpExpr::UnaryOpExpr(Token opToken, Expr* expr)
    : Expr(opToken), expr(NOT_NULL(expr)) {
    QualType type = expr->getQualType().getUnqualifiedType();
    if (type->isIntType() || type->isCharType()) {
        setQualType(type);
    } else if (!type->isErrorType()) {
        // Report type error, but we need to suppress warning on ErrorType,
        // which should have been reported.
        std::stringstream ss;
        ss << "Invalid argument type '" << type << "' to unary expression";
        reportError(ErrorInfo::Type::TYPECHECK_UNARY_EXPR, opToken, ss.str());
    }
}

void SwitchStmt::push_back(CaseBranch* branch) {
    if (auto it = branches.find(branch); it == branches.end()) {
        branches.emplace_back(branch);
    } else {
        reportError(ErrorInfo::Type::DUPLICATE_SWITCH_TAG,
                    branch->getKeywordToken(), "Duplicate case value");
    }
}

size_t SwitchStmt::BranchHash::operator()(CaseBranch* branch) const {
    CaseBranch::Tag tag = branch->getTag();
    if (tag.isDefault()) return ~(static_cast<std::size_t>(-1) >> 1);
    return tag.getCaseNumber()->getValue();
}

bool SwitchStmt::BranchEqual::operator()(CaseBranch* b1, CaseBranch* b2) const {
    CaseBranch::Tag tag1 = b1->getTag();
    CaseBranch::Tag tag2 = b2->getTag();
    if (tag1.isDefault() && tag2.isDefault()) return true;
    if (tag1.isCase() && tag2.isCase()) {
        return tag1.getCaseNumber()->getValue() ==
               tag2.getCaseNumber()->getValue();
    }
    return false;
}

void PrintfStmt::push_back(Identifier type, Expr* param) {
    // Type checking
    auto getExpectedType = [&]() -> std::unordered_set<Type*> {
        switch (type) {
            case D:
                return {Type::getIntType()};
            case S: {
                QualType baseType = Type::getCharType();
                return {PointerType::get(baseType),
                        PointerType::get(baseType.withConst())};
            }
            case C:
                return {Type::getCharType()};
            default:
                return {};
        }
    };
    auto expectedTypes = getExpectedType();
    if (expectedTypes.empty()) {
        std::stringstream ss;
        ss << "Invalid conversion specifier '" << static_cast<char>(type)
           << '\'';
        reportError(ErrorInfo::Type::PRINTF_INVALID_SPEDIFIER, strconToken,
                    ss.str());
    } else if (expectedTypes.count(param->getType()) == 0) {
        std::stringstream ss;
        ss << "Param type " << param->getType()
           << " is incompatible to modifier %" << static_cast<char>(type)
           << '.';
        reportError(ErrorInfo::Type::TYPECHECK_ARGS_INCOMPATIBLE,
                    param->getKeywordToken(), ss.str());
    } else {
        params.push_back(std::make_pair(type, param));
    }
}
