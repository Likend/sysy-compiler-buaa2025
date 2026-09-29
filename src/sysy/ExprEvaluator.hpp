#pragma once

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "ir/BasicBlock.hpp"
#include "ir/IRBuilder.hpp"
#include "ir/Value.hpp"
#include "sysy/ASTNode.hpp"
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

    result operator()(Expr*);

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

    result eval(Expr*, AccessPath);
    result eval(IntLiteralExpr*, AccessPath);
    result eval(StringLiteralExpr*, AccessPath);
    result eval(DeclRefExpr*, AccessPath);
    result eval(CastExpr*, AccessPath);
    result eval(FuncCallExpr*, AccessPath);
    result eval(ArrayAccessExpr*, AccessPath);
    result eval(BinaryOpExpr*, AccessPath);
    result eval(UnaryOpExpr*, AccessPath);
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

    result evalRValue(Expr*);
    result evalRValue(IntLiteralExpr*);
    result evalRValue(StringLiteralExpr*);
    result evalRValue(CastExpr*);
    result evalRValue(FuncCallExpr*);
    result evalRValue(DeclRefExpr*);
    result evalRValue(ArrayAccessExpr*);
    result evalRValue(BinaryOpExpr*);
    result evalRValue(UnaryOpExpr*);

    /// Evaluater AstNode as L-value expressions.
    /// @return An address value for this L-value.
    result evalLValue(Expr*);
    result evalLValue(DeclRefExpr*);
    result evalLValue(ArrayAccessExpr*);

    void evalCondition(Expr*, ir::BasicBlock* trueBB, ir::BasicBlock* falseBB);
    void evalConditionAnd(BinaryOpExpr*, ir::BasicBlock* trueBB,
                          ir::BasicBlock* falseBB);
    void evalConditionOr(BinaryOpExpr*, ir::BasicBlock* trueBB,
                         ir::BasicBlock* falseBB);

   private:
    const std::unordered_map<Decl*, ir::Value*>& declMap;
    ir::IRBuilder&                               builder;
};
}  // namespace sysy
