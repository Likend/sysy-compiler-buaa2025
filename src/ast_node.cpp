#include "ast_node.hpp"

#include <optional>
#include <sstream>

#include "error.hpp"
#include "ExprEvaluator.hpp"
#include "type.hpp"
#include "util/assert.hpp"

// #include <algorithm>

// #include "ir/BasicBlock.hpp"
// #include "ir/Constants.hpp"s
// #include "ir/Function.hpp"
// #include "ir/Type.hpp"
// #include "ir/Value.hpp"
// #include "symbol_table.hpp"
// #include "type.hpp"
// #include "util/assert.hpp"

// void CompUnit::preDefine() {
//     // declare i32 @getint()          ; 读取一个整数
//     preDefineExternalFunction("getint", Type::getIntType(), {});
//     // declare i32 @getchar()
//     preDefineExternalFunction("getchar", Type::getIntType(), {});
//     // declare i32 @getarray(i32*)
//     preDefineExternalFunction("getarray", Type::getIntType(),
//                               {PointerType::get(Type::getIntType())});
//     // declare void @putint(i32)      ; 输出一个整数
//     preDefineExternalFunction("putint", Type::getVoidType(),
//                               {Type::getIntType()});
//     // declare void @putch(i32)       ; 输出一个字符
//     preDefineExternalFunction("putch", Type::getVoidType(),
//                               {Type::getIntType()});
//     // declare void @putstr(i8*)       ; 输出字符串
//     preDefineExternalFunction("putstr", Type::getVoidType(),
//                               {PointerType::get(Type::getCharType())});
//     // declare init global function
//     auto* initFuncTy   = ir::FunctionType::get(builder.getVoidTy(), {},
//     false); ctx.initGlobalFunc = ir::Function::Create(
//         initFuncTy, ir::Function::InternalLinkage, ".init", module);
//     ctx.initGlobalBB =
//         ir::BasicBlock::Create(llvmContext, "init", ctx.initGlobalFunc);
// }

// SymbolAttr& CompUnit::preDefineExternalFunction(
//     std::string_view name, Type* returnType,
//     std::initializer_list<Type*> argTypes) {
//     auto* functionType  = FunctionType::get(returnType, argTypes);
//     auto* functionValue = ir::Function::Create(functionType->toIr(builder),
//                                                ir::Function::ExternalLinkage,
//                                                std::string{name}, module);
//     return symbolTable.try_add_symbol(name,
//                                       SymbolAttr{functionType,
//                                       functionValue});
// }

// void CompUnit::genCode() {
//     for (auto& declare : declares) {
//         declare->genCode(ctx);
//     }

//     // Finish initGlobalFunc
//     ctx.builder.SetInsertPoint(ctx.initGlobalBB);
//     ctx.builder.CreateRetVoid();
// }

// void VarDecl::genCode(VisitorContext& ctx) {
//     for (auto& varDef : defs) {
//         varDef.genCode(ctx);
//     }
// }

// void VarDef::genCode(VisitorContext&ctx) {
//     bool isGlobalScope = ctx.builder.GetInsertBlock() == nullptr || isStatic;
//     // Allocate addres
//     ir::Value* lalloc

// }

// Evaluation IntLiteralExp::eval(VisitorContext& ctx) {
//     return {/*value=*/ctx.builder.getInt32(value.evaluate_number()),
//             /*addr= */ ctx.builder.getPoisonPtr(),
//             /*type= */ Type::getIntType()};
// }

// Evaluation VarExp::eval(VisitorContext& ctx) {
//     const SymbolTable::Record* symbol =
//         ctx.symbol_table.find(identifier.content);
//     ASSERT(symbol);
//     ir::Value* addr = symbol->attr.addr;
//     Type*      type = symbol->attr.type;

//     if (auto* arrayType = dynamic_cast<ArrayType*>(type)) {
//         type = PointerType::get(arrayType->getBaseType());
//     }
//     ir::Type*  irType = type->toIr(ctx.builder);
//     ir::Value* value =
//         ctx.builder.CreateLoad(irType, addr, "load." + symbol->name);

//     return {value, addr, type};
// }

// Evaluation FuncCallExp::eval(VisitorContext& ctx) {
//     const SymbolTable::Record* functionSymbol =
//         NOT_NULL(ctx.symbol_table.find(functionIdentifier.content));
//     auto* functionValue =
//         NOT_NULL(dynamic_cast<ir::Function*>(functionSymbol->attr.addr));
//     auto* functionType =
//         NOT_NULL(dynamic_cast<FunctionType*>(functionSymbol->attr.type));

//     // return void 函数不能有 name
//     std::string call_name;
//     if (functionValue->getFunctionType()->getReturnType() !=
//         ctx.builder.getVoidTy()) {
//         call_name = "call." + functionSymbol->name;
//     }

//     std::vector<ir::Value*> args_value;
//     std::transform(params.begin(), params.end(),
//     std::back_inserter(args_value),
//                    [&ctx](const std::unique_ptr<Exp>& param) {
//                        return param->eval(ctx).value;
//                    });

//     ir::Value* value = ctx.builder.CreateCall(
//         functionValue->getFunctionType(), functionValue, args_value,
//         call_name);
//     return {/*value*/ value,
//             /*addr */ ctx.builder.getPoisonPtr(),
//             /*type */ functionType->getReturnType()};
// }

// Evaluation ArrayAccessExp::eval(VisitorContext& ctx) {
//     Evaluation   baseEval  = base->eval(ctx);
//     Evaluation   indexEval = index->eval(ctx);
//     PointerType* pointerType =
//         NOT_NULL(dynamic_cast<PointerType*>(baseEval.type));
//     Type* pointeeType = pointerType->getPointeeType();
//     ASSERT(indexEval.type == Type::getIntType());

//     ir::Value* addr =
//         ctx.builder.CreateGEP(pointeeType->toIr(ctx.builder), baseEval.value,
//                               {indexEval.value}, "gep");
//     ir::Value* value = ctx.builder.CreateLoad(pointeeType->toIr(ctx.builder),
//                                               addr, "load.array");
//     return {value, addr, pointeeType};
// }

// Evaluation BinaryOpExp::eval(VisitorContext& ctx) {
//     Evaluation lhsEval = lhs->eval(ctx);
//     Evaluation rhsEval = rhs->eval(ctx);

//     ir::Value* l = lhsEval.value;
//     ir::Value* r = rhsEval.value;

//     ir::Value* value = ir::PoisonValue::get(l->getType());
//     switch (op) {
//         case Token::Type::PLUS:  // +
//             value = ctx.builder.CreateNSWAdd(l, r, "add");
//             break;
//         case Token::Type::MINU:  // -
//             value = ctx.builder.CreateNSWSub(l, r, "sub");
//             break;
//         case Token::Type::MULT:  // *
//             value = ctx.builder.CreateNSWMul(l, r, "mul");
//             break;
//         case Token::Type::DIV:  // /
//             value = ctx.builder.CreateSDiv(l, r, "div");
//             break;
//         case Token::Type::MOD:  // %
//             value = ctx.builder.CreateSRem(l, r, "mod");
//             break;
//         case Token::Type::LSS: {  // <
//             auto* v = ctx.builder.CreateICmpSLT(l, r, "slt");
//             value = ctx.builder.CreateZExt(v, ctx.builder.getInt32Ty(),
//             "ext"); break;
//         }
//         case Token::Type::LEQ: {  // <=
//             auto* v = ctx.builder.CreateICmpSLE(l, r, "sle");
//             value = ctx.builder.CreateZExt(v, ctx.builder.getInt32Ty(),
//             "ext"); break;
//         }
//         case Token::Type::GRE: {  // >
//             auto* v = ctx.builder.CreateICmpSGT(l, r, "sgt");
//             value = ctx.builder.CreateZExt(v, ctx.builder.getInt32Ty(),
//             "ext"); break;
//         }
//         case Token::Type::GEQ: {  // >=
//             auto* v = ctx.builder.CreateICmpSGE(l, r, "sge");
//             value = ctx.builder.CreateZExt(v, ctx.builder.getInt32Ty(),
//             "ext"); break;
//         }
//         case Token::Type::EQL: {  // ==
//             auto* v = ctx.builder.CreateICmpEQ(l, r, "eq");
//             value = ctx.builder.CreateZExt(v, ctx.builder.getInt32Ty(),
//             "ext"); break;
//         }
//         case Token::Type::NEQ: {  // !=
//             auto* v = ctx.builder.CreateICmpNE(l, r, "ne");
//             value = ctx.builder.CreateZExt(v, ctx.builder.getInt32Ty(),
//             "ext"); break;
//         }
//             DEFAULT_UNREACHABLE();
//     }
//     return {/*value=*/value, /*addr=*/ctx.builder.getPoisonPtr(),
//             /*type=*/lhsEval.type};
// }

// Evaluation UnaryOpExp::eval(VisitorContext& ctx) {
//     Evaluation expEval = exp->eval(ctx);
//     ir::Value* val     = expEval.value;
//     switch (op) {
//         case Token::Type::PLUS:
//             break;
//         case Token::Type::MINU:
//             val = ctx.builder.CreateNSWNeg(val, "neg");
//             break;
//         case Token::Type::NOT:
//             val =
//                 ctx.builder.CreateICmpEQ(val, ctx.builder.getInt32(0),
//                 "cmp0");
//             val = ctx.builder.CreateZExt(val, ctx.builder.getInt32Ty(),
//             "ext"); break;
//         default:
//             UNREACHABLE();
//     }
//     return {/*value=*/val, /*addr=*/ctx.builder.getPoisonPtr(),
//             /*type=*/expEval.type};
// }

// void SingleCond::genCode(CondVisitorContext& ctx) {
//     Evaluation expEval = exp->eval(ctx);
//     ASSERT(expEval.type == Type::getIntType());
//     ir::Value* val = expEval.value;
//     val = ctx.builder.CreateICmpNE(val, ctx.builder.getInt32(0), "tobool");
//     ctx.builder.CreateCondBr(val, ctx.true_bb, ctx.false_bb);
// }

// void LAndCond::genCode(CondVisitorContext& ctx) {
//     ir::BasicBlock* next_bb =
//         ir::BasicBlock::Create(ctx.builder.getContext(), "land.next",
//                                ctx.builder.GetInsertBlock()->parent());
//     CondVisitorContext forwardCtx{static_cast<VisitorContext&>(ctx),
//                                   /*true_bb =*/next_bb,
//                                   /*false_bb=*/ctx.false_bb};
//     lhs->genCode(forwardCtx);
//     ctx.builder.SetInsertPoint(next_bb);
//     rhs->genCode(ctx);
// }

// void LOrCond::genCode(CondVisitorContext& ctx) {
//     ir::BasicBlock* next_bb =
//         ir::BasicBlock::Create(ctx.builder.getContext(), "lor.next",
//                                ctx.builder.GetInsertBlock()->parent());
//     CondVisitorContext forwardCtx{static_cast<VisitorContext&>(ctx),
//                                   /*true_bb =*/ctx.true_bb,
//                                   /*false_bb=*/next_bb};
//     lhs->genCode(forwardCtx);
//     ctx.builder.SetInsertPoint(next_bb);
//     rhs->genCode(ctx);
// }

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
    std::vector<Type*> paramTypes;
    paramTypes.reserve(paramsLs.size());
    for (auto* vd : paramsLs) paramTypes.push_back(vd->getType());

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
