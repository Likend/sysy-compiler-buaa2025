#include "ExprEvaluator.hpp"

#include <cstddef>
#include <cstdint>

#include "ASTNode.hpp"
#include "ir/BasicBlock.hpp"
#include "ir/Value.hpp"
#include "Type.hpp"
#include "util/assert.hpp"

using namespace sysy;

using std::int32_t;
using std::string;

auto ExprConstEvaluator::operator()(Exp* expr) -> result {
    return eval(expr, AccessPath{});
}

auto ExprConstEvaluator::eval(Exp* e, AccessPath path) -> result {
    NOT_NULL(e);

    if (auto* ile = dynamic_cast<IntLiteralExp*>(e))
        return eval(ile, std::move(path));
    else if (auto* sle = dynamic_cast<StringLiteralExp*>(e))
        return eval(sle, std::move(path));
    else if (auto* dre = dynamic_cast<DeclRefExp*>(e))
        return eval(dre, std::move(path));
    else if (auto* ire = dynamic_cast<CastExpr*>(e))
        return eval(ire, std::move(path));
    else if (auto* fce = dynamic_cast<FuncCallExp*>(e))
        return eval(fce, std::move(path));
    else if (auto* aae = dynamic_cast<ArrayAccessExp*>(e))
        return eval(aae, std::move(path));
    else if (auto* boe = dynamic_cast<BinaryOpExp*>(e))
        return eval(boe, std::move(path));
    else if (auto* uoe = dynamic_cast<UnaryOpExp*>(e))
        return eval(uoe, std::move(path));

    UNREACHABLE();
}

auto ExprConstEvaluator::eval(IntLiteralExp* ile, AccessPath path) -> result {
    if (path.empty())
        return result::Success{ile->getValue()};
    else
        return result::Fail{};
}

auto ExprConstEvaluator::eval(StringLiteralExp* sle, AccessPath path)
    -> result {
    if (path.size() == 1) {
        return path[0].match(
            [sle](const AccessPathPart::Index& index) -> result {
                int32_t idx = index.Val;
                string  str = sle->getValue();
                if (static_cast<size_t>(idx) < str.size())
                    return result::Success{str[idx]};
                else
                    return result::Fail{};
            },
            [](const auto&) -> result { return result::Fail{}; });
    }
    return result::Fail{};
}

auto ExprConstEvaluator::eval(DeclRefExp* dre, AccessPath path) -> result {
    Decl* decl = dre->getDecl();
    if (!decl) return result::Fail{};

    if (auto* vd = dynamic_cast<VarDecl*>(decl)) {
        if (!vd->isConst()) return result::Fail{};

        size_t accessInitIndex = -1;
        if (!vd->isArray() && path.size() == 0)
            accessInitIndex = 0;
        else if (vd->isArray() && path.size() == 1)
            accessInitIndex = path[0].match(
                [](const AccessPathPart::Index& index) { return index.Val; },
                [](const auto&) { return -1; });

        size_t maxInit = vd->getArraySize().value_or(1);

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

auto ExprConstEvaluator::eval(FuncCallExp*, AccessPath) -> result {
    return result::Fail{};
}

auto ExprConstEvaluator::eval(ArrayAccessExp* aae, AccessPath path) -> result {
    return eval(aae->getIndexExp(), AccessPath{})
        .match(
            [&](const result::Success& suc) {
                path.push_back(AccessPathPart::Index{suc.Val});
                return eval(aae->getBaseExp(), std::move(path));
            },
            [](const result::Fail& f) -> result { return f; });
}

auto ExprConstEvaluator::eval(BinaryOpExp* boe, AccessPath path) -> result {
    if (path.size() > 0) return result::Fail{};

    auto lhsResult = eval(boe->getLhsExp(), AccessPath{});
    if (!lhsResult) return result::Fail{};
    auto rhsResult = eval(boe->getRhsExp(), AccessPath{});
    if (!rhsResult) return result::Fail{};

    auto l = lhsResult.get<result::Success>().Val;
    auto r = rhsResult.get<result::Success>().Val;

    switch (boe->getOperator()) {
        case BinaryOpExp::Op::PLUS:
            return result::Success{l + r};
        case BinaryOpExp::Op::MINU:
            return result::Success{l - r};
        case BinaryOpExp::Op::MULT:
            return result::Success{l * r};
        case BinaryOpExp::Op::DIV:
            if (r) return result::Success{l / r};
            break;
        case BinaryOpExp::Op::MOD:
            if (r) return result::Success{l % r};
            break;
        case BinaryOpExp::Op::LSS:
            return result::Success{l < r};
        case BinaryOpExp::Op::LEQ:
            return result::Success{l <= r};
        case BinaryOpExp::Op::GRE:
            return result::Success{l > r};
        case BinaryOpExp::Op::GEQ:
            return result::Success{l >= r};
        case BinaryOpExp::Op::EQL:
            return result::Success{l == r};
        case BinaryOpExp::Op::NEQ:
            return result::Success{l != r};
        case BinaryOpExp::Op::AND:
            return result::Success{l && r};
        case BinaryOpExp::Op::OR:
            return result::Success{l || r};
        case BinaryOpExp::Op::ASSIGN:
            return result::Success{r};
    }
    return result::Fail{};
}

auto ExprConstEvaluator::eval(UnaryOpExp* uoe, AccessPath path) -> result {
    if (path.size() > 0) return result::Fail{};

    auto exprResult = eval(uoe, AccessPath{});
    if (!exprResult) return result::Fail{};

    auto e = exprResult.get<result::Success>().Val;

    switch (uoe->getOperator()) {
        case UnaryOpExp::Op::PLUS:
            return result::Success{+e};
        case UnaryOpExp::Op::MINU:
            return result::Success{-e};
        case UnaryOpExp::Op::NOT:
            return result::Success{!e};
    }
    UNREACHABLE();
}

auto ExprValueEvaluator::evalRValue(Exp* e) -> result {
    NOT_NULL(e);
    ASSERT_WITH(!e->getType()->isErrorType(), "Expr type is ErrorType");

    if (auto* ile = dynamic_cast<IntLiteralExp*>(e))
        return evalRValue(ile);
    else if (auto* sle = dynamic_cast<StringLiteralExp*>(e))
        return evalRValue(sle);
    else if (auto* dre = dynamic_cast<DeclRefExp*>(e))
        return evalRValue(dre);
    else if (auto* fce = dynamic_cast<FuncCallExp*>(e))
        return evalRValue(fce);
    else if (auto* aae = dynamic_cast<ArrayAccessExp*>(e))
        return evalRValue(aae);
    else if (auto* boe = dynamic_cast<BinaryOpExp*>(e))
        return evalRValue(boe);
    else if (auto* uoe = dynamic_cast<UnaryOpExp*>(e))
        return evalRValue(uoe);
    else if (auto* ce = dynamic_cast<CastExpr*>(e))
        return evalRValue(ce);
    UNREACHABLE();
}

auto ExprValueEvaluator::evalRValue(IntLiteralExp* ile) -> result {
    NOT_NULL(ile);
    Type* type = ile->getType();
    if (type->isIntType()) {
        return {/*value=*/builder.getInt32(ile->getValue())};
    } else if (type->isCharType()) {
        return {/*value=*/builder.getInt8(ile->getValue())};
    }
    UNREACHABLE();
}

auto ExprValueEvaluator::evalRValue(StringLiteralExp* sle) -> result {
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
            v = builder.CreateSExtOrTrunc(v, ce->getDestType()->toIr(builder),
                                          "cast");
            return {v};
        }
    }
    UNREACHABLE();
}

auto ExprValueEvaluator::evalRValue(FuncCallExp* fce) -> result {
    NOT_NULL(fce);

    // Evaluate function pointer.
    Exp*       funcExpr = fce->getFuncExpr();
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

auto ExprValueEvaluator::evalRValue(DeclRefExp* dre) -> result {
    NOT_NULL(dre);

    ir::Value* addr = evalLValue(dre).value;
    return {
        builder.CreateLoad(dre->getType()->toIr(builder), addr, "load.dre")};
}

auto ExprValueEvaluator::evalRValue(ArrayAccessExp* aae) -> result {
    NOT_NULL(aae);

    ir::Value* addr = evalLValue(aae).value;
    return {
        builder.CreateLoad(aae->getType()->toIr(builder), addr, "load.aae")};
}

auto ExprValueEvaluator::evalRValue(BinaryOpExp* boe) -> result {
    NOT_NULL(boe);

    Exp* lExpr = boe->getLhsExp();
    Exp* rExpr = boe->getRhsExp();

    ir::Value* l;
    ir::Value* r = evalRValue(rExpr).value;

    if (boe->getOperator() == BinaryOpExp::Op::ASSIGN) {
        // LHS is LValue, `l` will be `ir::PointerType*`
        l = evalLValue(lExpr).value;
        builder.CreateStore(/*val=*/r, /*ptr=*/l);
        return {r};
    }

    l = evalRValue(lExpr).value;

    ir::Value* v;
    switch (boe->getOperator()) {
        case BinaryOpExp::Op::PLUS:
            v = builder.CreateNSWAdd(l, r, "add");
            break;
        case BinaryOpExp::Op::MINU:
            v = builder.CreateNSWSub(l, r, "sub");
            break;
        case BinaryOpExp::Op::MULT:
            v = builder.CreateNSWMul(l, r, "mul");
            break;
        case BinaryOpExp::Op::DIV:
            v = builder.CreateSDiv(l, r, "sdiv");
            break;
        case BinaryOpExp::Op::MOD:
            v = builder.CreateSRem(l, r, "srem");
            break;
        case BinaryOpExp::Op::LSS:
            v = builder.CreateICmpSLT(l, r, "slt");
            v = builder.CreateZExt(v, builder.getInt32Ty(), "ext");
            break;
        case BinaryOpExp::Op::LEQ:
            v = builder.CreateICmpSLE(l, r, "sle");
            v = builder.CreateZExt(v, builder.getInt32Ty(), "ext");
            break;
        case BinaryOpExp::Op::GRE:
            v = builder.CreateICmpSGT(l, r, "sgt");
            v = builder.CreateZExt(v, builder.getInt32Ty(), "ext");
            break;
        case BinaryOpExp::Op::GEQ:
            v = builder.CreateICmpSGE(l, r, "sge");
            v = builder.CreateZExt(v, builder.getInt32Ty(), "ext");
            break;
        case BinaryOpExp::Op::EQL:
            v = builder.CreateICmpEQ(l, r, "eq");
            v = builder.CreateZExt(v, builder.getInt32Ty(), "ext");
            break;
        case BinaryOpExp::Op::NEQ:
            v = builder.CreateICmpNE(l, r, "ne");
            v = builder.CreateZExt(v, builder.getInt32Ty(), "ext");
            break;
        case BinaryOpExp::Op::AND:
            // TODO: requires PHI nodes
            // ir::BasicBlock* rhsBB =
            //     ir::BasicBlock::Create(builder.getContext(),
            //     "land.rhs",
            //                            builder.GetInsertBlock()->parent());
            // ir::BasicBlock* endBB =
            //     ir::BasicBlock::Create(builder.getContext(),
            //     "land.end",
            //                            builder.GetInsertBlock()->parent());
        case BinaryOpExp::Op::OR:
            // TODO
        case BinaryOpExp::Op::ASSIGN:
            UNREACHABLE();
    }

    return {v};
}

auto ExprValueEvaluator::evalRValue(UnaryOpExp* uoe) -> result {
    NOT_NULL(uoe);
    Exp*       e = uoe->getExp();
    ir::Value* v = evalRValue(e).value;

    switch (uoe->getOperator()) {
        case UnaryOpExp::Op::PLUS:
            break;
        case UnaryOpExp::Op::MINU:
            // v = 0 - v;
            v = builder.CreateNSWSub(builder.getInt32(0), v, "minu");
            break;
        case UnaryOpExp::Op::NOT:
            v = builder.CreateICmpEQ(builder.getInt32(0), v, "not");
            v = builder.CreateZExt(v, builder.getInt32Ty(), "ext");
            break;
    }

    return {v};
}

auto ExprValueEvaluator::evalLValue(Exp* e) -> result {
    NOT_NULL(e);
    ASSERT_WITH(!e->getType()->isErrorType(), "Expr type is ErrorType");

    if (auto* dre = dynamic_cast<DeclRefExp*>(e)) {
        return evalLValue(dre);
    } else if (auto* aae = dynamic_cast<ArrayAccessExp*>(e)) {
        return evalLValue(aae);
    }

    UNREACHABLE();
}

auto ExprValueEvaluator::evalLValue(DeclRefExp* dre) -> result {
    NOT_NULL(dre);

    Decl*      decl = dre->getDecl();
    ir::Value* addr = declMap.at(decl);
    return {addr};
}

auto ExprValueEvaluator::evalLValue(ArrayAccessExp* aae) -> result {
    NOT_NULL(aae);

    // Evaluate array pointer expression.
    Exp*       arrExpr = aae->getBaseExp();
    ir::Value* arrVal  = evalRValue(arrExpr).value;

    // Evaluate index expression.
    Exp*       idxExpr = aae->getIndexExp();
    ir::Value* idxVal  = evalRValue(idxExpr).value;

    return {builder.CreateGEP(
        /*pointeeTy=*/aae->getType()->toIr(builder),
        /*ptr=*/arrVal, {idxVal}, "access")};
}

void ExprValueEvaluator::evalCondition(Exp* e, ir::BasicBlock* trueBB,
                                       ir::BasicBlock* falseBB) {
    if (auto* bop = dynamic_cast<BinaryOpExp*>(e)) {
        switch (bop->getOperator()) {
            case BinaryOpExp::Op::AND:
                return evalConditionAnd(bop, trueBB, falseBB);
            case BinaryOpExp::Op::OR:
                return evalConditionOr(bop, trueBB, falseBB);
            default:
                break;
        }
    }

    ir::Value* val = evalRValue(e).value;
    val            = builder.CreateICmpNE(val, builder.getInt32(0), "tobool");
    builder.CreateCondBr(val, trueBB, falseBB);
}

void ExprValueEvaluator::evalConditionAnd(BinaryOpExp*    bop,
                                          ir::BasicBlock* trueBB,
                                          ir::BasicBlock* falseBB) {
    ASSERT_WITH(bop->getOperator() == BinaryOpExp::Op::AND, "Must be LAnd");
    ir::BasicBlock* nextBB =
        ir::BasicBlock::Create(builder.getContext(), "land.next");
    Exp* lhs = bop->getLhsExp();
    Exp* rhs = bop->getRhsExp();
    evalCondition(lhs, nextBB, falseBB);
    builder.SetInsertPoint(nextBB);
    evalCondition(rhs, trueBB, falseBB);
}

void ExprValueEvaluator::evalConditionOr(BinaryOpExp*    bop,
                                         ir::BasicBlock* trueBB,
                                         ir::BasicBlock* falseBB) {
    ASSERT_WITH(bop->getOperator() == BinaryOpExp::Op::OR, "Must be LOr");
    ir::BasicBlock* nextBB =
        ir::BasicBlock::Create(builder.getContext(), "lor.next");
    Exp* lhs = bop->getLhsExp();
    Exp* rhs = bop->getRhsExp();
    evalCondition(lhs, trueBB, nextBB);
    builder.SetInsertPoint(nextBB);
    evalCondition(rhs, trueBB, falseBB);
}
