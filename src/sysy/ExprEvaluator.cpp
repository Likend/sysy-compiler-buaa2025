#include "ExprEvaluator.hpp"

#include <cstddef>
#include <cstdint>

#include "ir/BasicBlock.hpp"
#include "ir/Type.hpp"
#include "ir/Value.hpp"
#include "sysy/ASTNode.hpp"
#include "sysy/Type.hpp"
#include "util/assert.hpp"

using namespace sysy;

using std::int32_t;
using std::string;

auto ExprConstEvaluator::operator()(Expr* expr) -> result {
    return eval(expr, AccessPath{});
}

auto ExprConstEvaluator::eval(Expr* e, AccessPath path) -> result {
    NOT_NULL(e);

    if (auto* ile = dynamic_cast<IntLiteralExpr*>(e))
        return eval(ile, std::move(path));
    else if (auto* sle = dynamic_cast<StringLiteralExpr*>(e))
        return eval(sle, std::move(path));
    else if (auto* dre = dynamic_cast<DeclRefExpr*>(e))
        return eval(dre, std::move(path));
    else if (auto* ire = dynamic_cast<CastExpr*>(e))
        return eval(ire, std::move(path));
    else if (auto* fce = dynamic_cast<FuncCallExpr*>(e))
        return eval(fce, std::move(path));
    else if (auto* aae = dynamic_cast<ArrayAccessExpr*>(e))
        return eval(aae, std::move(path));
    else if (auto* boe = dynamic_cast<BinaryOpExpr*>(e))
        return eval(boe, std::move(path));
    else if (auto* uoe = dynamic_cast<UnaryOpExpr*>(e))
        return eval(uoe, std::move(path));

    UNREACHABLE();
}

auto ExprConstEvaluator::eval(IntLiteralExpr* ile, AccessPath path) -> result {
    if (path.empty())
        return result::Success{ile->getValue()};
    else
        return result::Fail{};
}

auto ExprConstEvaluator::eval(StringLiteralExpr* sle, AccessPath path)
    -> result {
    if (path.size() == 1) {
        return path[0].match(
            [sle](const AccessPathPart::Index& index) -> result {
                int32_t idx = index.Val;
                string  str = sle->getValue();
                if (static_cast<std::size_t>(idx) < str.size())
                    return result::Success{str[idx]};
                else
                    return result::Fail{};
            },
            [](const auto&) -> result { return result::Fail{}; });
    }
    return result::Fail{};
}

auto ExprConstEvaluator::eval(DeclRefExpr* dre, AccessPath path) -> result {
    Decl* decl = dre->getDecl();
    if (!decl) return result::Fail{};

    if (auto* vd = dynamic_cast<VarDecl*>(decl)) {
        if (!vd->isConst()) return result::Fail{};

        std::size_t accessInitIndex = -1;
        if (!vd->isArray() && path.empty())
            accessInitIndex = 0;
        else if (vd->isArray() && path.size() == 1)
            accessInitIndex = path[0].match(
                [](const AccessPathPart::Index& index) { return index.Val; },
                [](const auto&) { return -1; });

        std::size_t maxInit = vd->getArraySize().value_or(1);

        if (accessInitIndex < maxInit) {
            if (accessInitIndex < vd->init_size())
                return eval(vd->inits()[accessInitIndex], AccessPath{});
            else
                return result::Success{0};
        }
    }
    // 函数声明均为非编译期常量
    return result::Fail{};
}

auto ExprConstEvaluator::eval(CastExpr* ce, AccessPath path) -> result {
    switch (ce->getKind()) {
        case CastExpr::LValueToRValue:
        case CastExpr::ArrayToPointerDecay:
        case CastExpr::FunctionToPointerDecay:
        // Both `char` and `int` types are stored in `result::Success:Val`
        case CastExpr::IntegralCast:
            return eval(ce->getBaseExpr(), std::move(path));
    }
    UNREACHABLE();
}

auto ExprConstEvaluator::eval(FuncCallExpr*, AccessPath) -> result {
    return result::Fail{};
}

auto ExprConstEvaluator::eval(ArrayAccessExpr* aae, AccessPath path) -> result {
    return eval(aae->getIndexExpr(), AccessPath{})
        .match(
            [&](const result::Success& suc) {
                path.push_back(AccessPathPart::Index{suc.Val});
                return eval(aae->getBaseExpr(), std::move(path));
            },
            [](const result::Fail& f) -> result { return f; });
}

auto ExprConstEvaluator::eval(BinaryOpExpr* boe, AccessPath path) -> result {
    if (!path.empty()) return result::Fail{};

    auto lhsResult = eval(boe->getLhsExpr(), AccessPath{});
    if (!lhsResult) return result::Fail{};
    auto rhsResult = eval(boe->getRhsExpr(), AccessPath{});
    if (!rhsResult) return result::Fail{};

    auto l = lhsResult.get<result::Success>().Val;
    auto r = rhsResult.get<result::Success>().Val;

    switch (boe->getOperator()) {
        case BinaryOpExpr::Op::PLUS:
            return result::Success{l + r};
        case BinaryOpExpr::Op::MINU:
            return result::Success{l - r};
        case BinaryOpExpr::Op::MULT:
            return result::Success{l * r};
        case BinaryOpExpr::Op::DIV:
            if (r) return result::Success{l / r};
            break;
        case BinaryOpExpr::Op::MOD:
            if (r) return result::Success{l % r};
            break;
        case BinaryOpExpr::Op::LSS:
            return result::Success{l < r};
        case BinaryOpExpr::Op::LEQ:
            return result::Success{l <= r};
        case BinaryOpExpr::Op::GRE:
            return result::Success{l > r};
        case BinaryOpExpr::Op::GEQ:
            return result::Success{l >= r};
        case BinaryOpExpr::Op::EQL:
            return result::Success{l == r};
        case BinaryOpExpr::Op::NEQ:
            return result::Success{l != r};
        case BinaryOpExpr::Op::AND:
            return result::Success{l && r};
        case BinaryOpExpr::Op::OR:
            return result::Success{l || r};
        case BinaryOpExpr::Op::ASSIGN:
            return result::Success{r};
    }
    return result::Fail{};
}

auto ExprConstEvaluator::eval(UnaryOpExpr* uoe, AccessPath path) -> result {
    if (!path.empty()) return result::Fail{};

    auto exprResult = eval(uoe->getExpr(), AccessPath{});
    if (!exprResult) return result::Fail{};

    auto e = exprResult.get<result::Success>().Val;

    switch (uoe->getOperator()) {
        case UnaryOpExpr::Op::PLUS:
            return result::Success{+e};
        case UnaryOpExpr::Op::MINU:
            return result::Success{-e};
        case UnaryOpExpr::Op::NOT:
            return result::Success{!e};
    }
    UNREACHABLE();
}

auto ExprValueEvaluator::evalRValue(Expr* e) -> result {
    NOT_NULL(e);
    ASSERT_WITH(!e->getType()->isErrorType(), "Expr type is ErrorType");

    if (auto* ile = dynamic_cast<IntLiteralExpr*>(e))
        return evalRValue(ile);
    else if (auto* sle = dynamic_cast<StringLiteralExpr*>(e))
        return evalRValue(sle);
    else if (auto* dre = dynamic_cast<DeclRefExpr*>(e))
        return evalRValue(dre);
    else if (auto* fce = dynamic_cast<FuncCallExpr*>(e))
        return evalRValue(fce);
    else if (auto* aae = dynamic_cast<ArrayAccessExpr*>(e))
        return evalRValue(aae);
    else if (auto* boe = dynamic_cast<BinaryOpExpr*>(e))
        return evalRValue(boe);
    else if (auto* uoe = dynamic_cast<UnaryOpExpr*>(e))
        return evalRValue(uoe);
    else if (auto* ce = dynamic_cast<CastExpr*>(e))
        return evalRValue(ce);
    UNREACHABLE();
}

auto ExprValueEvaluator::evalRValue(IntLiteralExpr* ile) -> result {
    NOT_NULL(ile);
    Type* type = ile->getType();
    if (type->isIntType()) {
        return {/*value=*/builder.getInt32(ile->getValue())};
    } else if (type->isCharType()) {
        return {/*value=*/builder.getInt8(ile->getValue())};
    }
    UNREACHABLE();
}

auto ExprValueEvaluator::evalRValue(StringLiteralExpr* sle) -> result {
    NOT_NULL(sle);
    return {/*value=*/
            builder.CreateGlobalString(sle->getValue(), ".str")};
}

auto ExprValueEvaluator::evalRValue(CastExpr* ce) -> result {
    NOT_NULL(ce);

    switch (ce->getKind()) {
        case CastExpr::LValueToRValue: {
            ir::Value* v = evalLValue(ce->getBaseExpr()).value;
            v            = builder.CreateLoad(ce->getType()->toIr(builder), v,
                                              "load.lval");
            return {v};
        }
        case CastExpr::ArrayToPointerDecay:
        case CastExpr::FunctionToPointerDecay:
            return evalRValue(ce->getBaseExpr());
        case CastExpr::IntegralCast: {
            ir::Value* v = evalRValue(ce->getBaseExpr()).value;
            v = builder.CreateZExtOrTrunc(v, ce->getDestType()->toIr(builder),
                                          "cast");
            return {v};
        }
    }
    UNREACHABLE();
}

auto ExprValueEvaluator::evalRValue(FuncCallExpr* fce) -> result {
    NOT_NULL(fce);

    // Evaluate function pointer.
    Expr*      funcExpr = fce->getFuncExpr();
    ir::Value* callee   = evalRValue(funcExpr).value;

    // Evaluate function arguments.
    std::vector<ir::Value*> args;
    for (auto* argExpr : fce->params()) {
        args.push_back(evalRValue(argExpr).value);
    }

    auto* pointerTy = NOT_NULL(dynamic_cast<PointerType*>(funcExpr->getType()));

    Type* funcPtrTy = pointerTy->getPointeeType().getType();
    auto* funcTy    = NOT_NULL(dynamic_cast<FunctionType*>(funcPtrTy));

    return {builder.CreateCall(funcTy->toIr(builder), callee, args, "call")};
}

auto ExprValueEvaluator::evalRValue(DeclRefExpr* dre) -> result {
    NOT_NULL(dre);
    return evalLValue(dre);
}

auto ExprValueEvaluator::evalRValue(ArrayAccessExpr* aae) -> result {
    NOT_NULL(aae);
    return evalLValue(aae);
}

auto ExprValueEvaluator::evalRValue(BinaryOpExpr* boe) -> result {
    NOT_NULL(boe);

    Expr* lExpr = boe->getLhsExpr();
    Expr* rExpr = boe->getRhsExpr();

    ir::Value* l;
    ir::Value* r = evalRValue(rExpr).value;

    if (boe->getOperator() == BinaryOpExpr::Op::ASSIGN) {
        // LHS is LValue, `l` will be `ir::PointerType*`
        l = evalLValue(lExpr).value;
        builder.CreateStore(/*val=*/r, /*ptr=*/l);
        return {r};
    }

    l = evalRValue(lExpr).value;

    ir::Value* v;
    switch (boe->getOperator()) {
        case BinaryOpExpr::Op::PLUS:
            v = builder.CreateNSWAdd(l, r, "add");
            break;
        case BinaryOpExpr::Op::MINU:
            v = builder.CreateNSWSub(l, r, "sub");
            break;
        case BinaryOpExpr::Op::MULT:
            v = builder.CreateNSWMul(l, r, "mul");
            break;
        case BinaryOpExpr::Op::DIV:
            v = builder.CreateSDiv(l, r, "sdiv");
            break;
        case BinaryOpExpr::Op::MOD:
            v = builder.CreateSRem(l, r, "srem");
            break;
        case BinaryOpExpr::Op::LSS:
            v = builder.CreateICmpSLT(l, r, "slt");
            v = builder.CreateZExt(v, builder.getInt32Ty(), "ext");
            break;
        case BinaryOpExpr::Op::LEQ:
            v = builder.CreateICmpSLE(l, r, "sle");
            v = builder.CreateZExt(v, builder.getInt32Ty(), "ext");
            break;
        case BinaryOpExpr::Op::GRE:
            v = builder.CreateICmpSGT(l, r, "sgt");
            v = builder.CreateZExt(v, builder.getInt32Ty(), "ext");
            break;
        case BinaryOpExpr::Op::GEQ:
            v = builder.CreateICmpSGE(l, r, "sge");
            v = builder.CreateZExt(v, builder.getInt32Ty(), "ext");
            break;
        case BinaryOpExpr::Op::EQL:
            v = builder.CreateICmpEQ(l, r, "eq");
            v = builder.CreateZExt(v, builder.getInt32Ty(), "ext");
            break;
        case BinaryOpExpr::Op::NEQ:
            v = builder.CreateICmpNE(l, r, "ne");
            v = builder.CreateZExt(v, builder.getInt32Ty(), "ext");
            break;
        case BinaryOpExpr::Op::AND:
            // TODO: requires PHI nodes
            // ir::BasicBlock* rhsBB =
            //     ir::BasicBlock::Create(builder.getContext(),
            //     "land.rhs",
            //                            builder.GetInsertBlock()->parent());
            // ir::BasicBlock* endBB =
            //     ir::BasicBlock::Create(builder.getContext(),
            //     "land.end",
            //                            builder.GetInsertBlock()->parent());
        case BinaryOpExpr::Op::OR:
            // TODO
        case BinaryOpExpr::Op::ASSIGN:
            UNREACHABLE();
    }

    return {v};
}

auto ExprValueEvaluator::evalRValue(UnaryOpExpr* uoe) -> result {
    NOT_NULL(uoe);
    Expr*      e = uoe->getExpr();
    ir::Value* v = evalRValue(e).value;
    ASSERT(v->getType()->isIntegerTy());
    auto* integerTy = static_cast<ir::IntegerType*>(v->getType());
    auto* constZero = ir::ConstantInt::get(integerTy, 0);

    switch (uoe->getOperator()) {
        case UnaryOpExpr::Op::PLUS:
            break;
        case UnaryOpExpr::Op::MINU:
            // v = 0 - v;
            v = builder.CreateNSWSub(constZero, v, "minu");
            break;
        case UnaryOpExpr::Op::NOT:
            v = builder.CreateICmpEQ(constZero, v, "not");
            v = builder.CreateZExt(v, builder.getInt32Ty(), "ext");
            break;
    }

    return {v};
}

auto ExprValueEvaluator::evalLValue(Expr* e) -> result {
    NOT_NULL(e);
    ASSERT_WITH(!e->getType()->isErrorType(), "Expr type is ErrorType");

    if (auto* dre = dynamic_cast<DeclRefExpr*>(e)) {
        return evalLValue(dre);
    } else if (auto* aae = dynamic_cast<ArrayAccessExpr*>(e)) {
        return evalLValue(aae);
    }

    UNREACHABLE();
}

auto ExprValueEvaluator::evalLValue(DeclRefExpr* dre) -> result {
    NOT_NULL(dre);

    Decl*      decl = dre->getDecl();
    ir::Value* addr = declMap.at(decl);
    return {addr};
}

auto ExprValueEvaluator::evalLValue(ArrayAccessExpr* aae) -> result {
    NOT_NULL(aae);

    // Evaluate array pointer expression.
    Expr*      arrExpr = aae->getBaseExpr();
    ir::Value* arrVal  = evalRValue(arrExpr).value;

    // Evaluate index expression.
    Expr*      idxExpr = aae->getIndexExpr();
    ir::Value* idxVal  = evalRValue(idxExpr).value;

    return {builder.CreateGEP(
        /*pointeeTy=*/aae->getType()->toIr(builder),
        /*ptr=*/arrVal, {idxVal}, "access")};
}

void ExprValueEvaluator::evalCondition(Expr* e, ir::BasicBlock* trueBB,
                                       ir::BasicBlock* falseBB) {
    if (auto* bop = dynamic_cast<BinaryOpExpr*>(e)) {
        switch (bop->getOperator()) {
            case BinaryOpExpr::Op::AND:
                return evalConditionAnd(bop, trueBB, falseBB);
            case BinaryOpExpr::Op::OR:
                return evalConditionOr(bop, trueBB, falseBB);
            default:
                break;
        }
    }

    ir::Value* val = evalRValue(e).value;
    val            = builder.CreateICmpNE(val, builder.getInt32(0), "tobool");
    builder.CreateCondBr(val, trueBB, falseBB);
}

void ExprValueEvaluator::evalConditionAnd(BinaryOpExpr*   bop,
                                          ir::BasicBlock* trueBB,
                                          ir::BasicBlock* falseBB) {
    ASSERT_WITH(bop->getOperator() == BinaryOpExpr::Op::AND, "Must be LAnd");
    ir::BasicBlock* nextBB = ir::BasicBlock::Create(
        builder.getContext(), "land.next", builder.GetInsertBlock()->parent());
    Expr* lhs = bop->getLhsExpr();
    Expr* rhs = bop->getRhsExpr();
    evalCondition(lhs, nextBB, falseBB);
    builder.SetInsertPoint(nextBB);
    evalCondition(rhs, trueBB, falseBB);
}

void ExprValueEvaluator::evalConditionOr(BinaryOpExpr*   bop,
                                         ir::BasicBlock* trueBB,
                                         ir::BasicBlock* falseBB) {
    ASSERT_WITH(bop->getOperator() == BinaryOpExpr::Op::OR, "Must be LOr");
    ir::BasicBlock* nextBB = ir::BasicBlock::Create(
        builder.getContext(), "lor.next", builder.GetInsertBlock()->parent());
    Expr* lhs = bop->getLhsExpr();
    Expr* rhs = bop->getRhsExpr();
    evalCondition(lhs, trueBB, nextBB);
    builder.SetInsertPoint(nextBB);
    evalCondition(rhs, trueBB, falseBB);
}
