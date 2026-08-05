#pragma once

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "ASTNode.hpp"
#include "ir/BasicBlock.hpp"
#include "ir/IRBuilder.hpp"
#include "ir/Value.hpp"
#include "util/AdtHelper.hpp"

namespace sysy {
class ExprConstEvaluator {
   public:
    class result {
       public:
        struct Success {
            std::int32_t Val;
        };
        struct Fail {};

        INJECT_ADT_BOILERPLATE(result, Success, Fail);

        operator bool() const {
            return match([](Success) { return true; },
                         [](Fail) { return false; });
        }

        Success getSuccess() const { return get<Success>(); }
    };

    result operator()(Exp*);

   private:
    struct AccessPathPart {
        struct Index {
            std::int32_t Val;
        };
        struct Call {
            std::unique_ptr<std::int32_t[]> params;
        };
        INJECT_ADT_BOILERPLATE(AccessPathPart, Index, Call);
    };
    using AccessPath = std::vector<AccessPathPart>;

    result eval(Exp*, AccessPath);
    result eval(IntLiteralExp*, AccessPath);
    result eval(StringLiteralExp*, AccessPath);
    result eval(DeclRefExp*, AccessPath);
    result eval(ImplicitCastExpr*, AccessPath);
    result eval(FuncCallExp*, AccessPath);
    result eval(ArrayAccessExp*, AccessPath);
    result eval(BinaryOpExp*, AccessPath);
    result eval(UnaryOpExp*, AccessPath);
};

class ExprValueEvaluator {
   public:
    /// @param declMap 变量声明与 `ir::Value*` 的映射，其中 `ir::Value*` 可能为
    /// `ir::AllocaInst*`
    ExprValueEvaluator(const std::unordered_map<Decl*, ir::Value*>& declMap,
                       ir::IRBuilder&                               irBuilder)
        : declMap(declMap), builder(irBuilder) {}

    struct result {
        ir::Value* value;
    };

    result evalRValue(Exp*);
    result evalRValue(IntLiteralExp*);
    result evalRValue(StringLiteralExp*);
    result evalRValue(ImplicitCastExpr*);
    result evalRValue(FuncCallExp*);
    result evalRValue(DeclRefExp*);
    result evalRValue(ArrayAccessExp*);
    result evalRValue(BinaryOpExp*);
    result evalRValue(UnaryOpExp*);

    /// Evaluater AstNode as L-value expressions.
    /// @return An address value for this L-value.
    result evalLValue(Exp*);
    result evalLValue(DeclRefExp*);
    result evalLValue(ArrayAccessExp*);

    void evalCondition(Exp*, ir::BasicBlock* trueBB, ir::BasicBlock* falseBB);
    void evalConditionAnd(BinaryOpExp*, ir::BasicBlock* trueBB,
                          ir::BasicBlock* falseBB);
    void evalConditionOr(BinaryOpExp*, ir::BasicBlock* trueBB,
                         ir::BasicBlock* falseBB);

   private:
    const std::unordered_map<Decl*, ir::Value*>& declMap;
    ir::IRBuilder&                               builder;
};
}  // namespace sysy
