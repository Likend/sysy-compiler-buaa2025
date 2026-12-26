#include "IRGenerator.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "ir/BasicBlock.hpp"
#include "ir/Constants.hpp"
#include "ir/Function.hpp"
#include "ir/GlobalValue.hpp"
#include "ir/Instructions.hpp"
#include "ir/LLVMContext.hpp"
#include "ir/Module.hpp"
#include "ir/Type.hpp"
#include "sysy/ASTNode.hpp"
#include "sysy/ExprEvaluator.hpp"
#include "sysy/Type.hpp"
#include "util/assert.hpp"

using namespace std::string_literals;
using namespace sysy;

using std::make_unique;
using std::unique_ptr;
using std::unordered_map;

namespace {
class IRGenWorker {
   public:
    IRGenWorker(ir::LLVMContext& context);

    unique_ptr<ir::Module> operator()(CompUnit*);

   private:
    void visitCompUnit(CompUnit*);
    void visitGlobalVarDecl(VarDecl*, std::string demanglePrefix = "");
    void visitLocalVarDecl(VarDecl*);
    void visitFuncDecl(FuncDecl*);
    void visitBlock(Block*);
    void visitStmt(Stmt*);
    void visitStmt(ExprStmt*);
    void visitStmt(BlockStmt*);
    void visitStmt(IfStmt*);
    void visitStmt(WhileStmt*);
    void visitStmt(SwitchStmt*);
    void visitStmt(BreakStmt*);
    void visitStmt(ContinueStmt*);
    void visitStmt(ReturnStmt*);
    void visitStmt(DeclStmt*);
    void visitStmt(PrintfStmt*);

    ir::ConstantString* PrepareGlobalStringInitializer(StringLiteralExpr*,
                                                       ir::Type* allocTy);
    ir::Constant* PrepareGlobalArrayInitializer(VarDecl*, ir::Type* allocTy,
                                                ir::GlobalVariable* allocAddr);
    ir::Constant* PrepareGlobalVarInitializer(VarDecl*, ir::Type* allocTy,
                                              ir::GlobalVariable* allocAddr);

    ir::LLVMContext&       context;
    unique_ptr<ir::Module> module = make_unique<ir::Module>("module", context);
    ir::IRBuilder          builder{context};

    ir::Function*   initGlobalFunc = nullptr;
    ir::BasicBlock* initGlobalBB   = nullptr;

    unordered_map<Decl*, ir::Value*>      declMap{};
    unordered_map<Stmt*, ir::BasicBlock*> breakTarget{};
    unordered_map<Stmt*, ir::BasicBlock*> continueTarget{};

    ExprConstEvaluator exprConstEvaluator{};
    ExprValueEvaluator exprValueEvaluator{declMap, builder};
};
}  // namespace

IRGenWorker::IRGenWorker(ir::LLVMContext& context) : context(context) {
    auto* initGlobalFuncTy =
        ir::FunctionType::get(builder.getVoidTy(), {}, false);
    initGlobalFunc = ir::Function::Create(
        initGlobalFuncTy, ir::GlobalValue::InternalLinkage, ".init", *module);
    initGlobalBB = ir::BasicBlock::Create(context, ".init", initGlobalFunc);
}

unique_ptr<ir::Module> IRGenWorker::operator()(CompUnit* cu) {
    visitCompUnit(cu);

    builder.SetInsertPoint(initGlobalBB);
    builder.CreateRetVoid();

    return std::move(module);
}

void IRGenWorker::visitCompUnit(CompUnit* cu) {
    for (Decl* globalDecl : *cu) {
        if (auto* varDecl = dynamic_cast<VarDecl*>(globalDecl)) {
            visitGlobalVarDecl(varDecl);
        } else if (auto* funcDecl = dynamic_cast<FuncDecl*>(globalDecl)) {
            visitFuncDecl(funcDecl);
        } else {
            UNREACHABLE();
        }
    }
}

void IRGenWorker::visitGlobalVarDecl(VarDecl* vd, std::string demanglePrefix) {
    ir::Type* allocTy   = vd->getQualType()->toIr(builder);
    auto*     allocAddr = ir::GlobalVariable::Create(
        *module, allocTy,
        /*isConstant=*/vd->isConst(),
        /*linkage=*/ir::GlobalValue::ExternalLinkage,
        /*initializer=*/nullptr,
        /*name=*/demanglePrefix + std::string{vd->getName()});

    // `prevInsertPoint` is null if we are in global scope.
    // Otherwise we are visiting a static variable.
    ir::BasicBlock* prevInsertPoint = builder.GetInsertBlock();
    builder.SetInsertPoint(initGlobalBB);

    // Prepare initializer
    ir::Constant* initializer;
    if (auto* strLiteralExpr = vd->castToStringLiteralExpr()) {
        initializer = PrepareGlobalStringInitializer(strLiteralExpr, allocTy);
    } else if (vd->isArray()) {
        initializer = PrepareGlobalArrayInitializer(vd, allocTy, allocAddr);
    } else {
        initializer = PrepareGlobalVarInitializer(vd, allocTy, allocAddr);
    }

    allocAddr->setInitializer(initializer);
    builder.SetInsertPoint(prevInsertPoint);

    declMap[vd] = allocAddr;
}

ir::ConstantString* IRGenWorker::PrepareGlobalStringInitializer(
    StringLiteralExpr* strLiteralExpr, ir::Type* allocTy) {
    std::size_t size = static_cast<ir::ArrayType*>(allocTy)->getNumElements();
    std::string str  = strLiteralExpr->getValue();
    str.resize(size, '\0');
    return ir::ConstantString::getString(builder.getContext(), std::move(str));
}

ir::Constant* IRGenWorker::PrepareGlobalArrayInitializer(
    VarDecl* vd, ir::Type* allocTy, ir::GlobalVariable* allocAddr) {
    auto* arrTy     = dynamic_cast<ArrayType*>(vd->getQualType().getType());
    auto* constZero = ir::ConstantInt::get(builder.getInt32Ty(), 0);

    if (vd->init_empty()) return ir::ConstantAggregateZero::get(allocTy);

    std::vector<ir::Constant*> initConstants(arrTy->getSize(), constZero);
    for (std::size_t i = 0; i < std::min(vd->init_size(), arrTy->getSize());
         i++) {
        Expr* currInitExpr = vd->inits()[i];
        auto  eval         = exprConstEvaluator(currInitExpr);
        if (eval) {
            initConstants[i] = ir::ConstantInt::get(builder.getInt32Ty(),
                                                    eval.getSuccess().Val);
        } else {
            ir::Value* currInitAddr = builder.CreateGEP(
                arrTy->getBaseType()->toIr(builder), allocAddr,
                {builder.getInt32(i)}, "ptr.arr." + std::to_string(i));
            ir::Value* currInitVal =
                exprValueEvaluator.evalRValue(currInitExpr).value;
            builder.CreateStore(currInitVal, currInitAddr);
        }
    }

    return ir::ConstantArray::get(static_cast<ir::ArrayType*>(allocTy),
                                  initConstants);
}

ir::Constant* IRGenWorker::PrepareGlobalVarInitializer(
    VarDecl* vd, ir::Type* allocTy, ir::GlobalVariable* allocAddr) {
    ASSERT(allocTy->isIntegerTy());
    auto* integerType = static_cast<ir::IntegerType*>(allocTy);
    auto* constZero   = ir::ConstantInt::get(integerType, 0);

    if (vd->init_empty()) return constZero;

    ASSERT(vd->init_size() == 1);
    Expr* currInitExpr = vd->inits()[0];
    auto  eval         = exprConstEvaluator(currInitExpr);
    if (eval) {
        ASSERT(allocTy->isIntegerTy());
        return ir::ConstantInt::get(static_cast<ir::IntegerType*>(allocTy),
                                    eval.getSuccess().Val);
    } else {
        ir::Value* currInitVal =
            exprValueEvaluator.evalRValue(currInitExpr).value;
        builder.CreateStore(currInitVal, allocAddr);
        return constZero;
    }
}

void IRGenWorker::visitLocalVarDecl(VarDecl* vd) {
    ir::Type* allocTy   = vd->getQualType()->toIr(builder);
    auto*     allocAddr = builder.CreateEntryBlockAlloca(
        allocTy, nullptr, "alloc."s.append(vd->getName()));

    // Init
    if (auto* strLiteralExpr = vd->castToStringLiteralExpr()) {
        auto* arrType = dynamic_cast<ArrayType*>(vd->getQualType().getType());
        std::size_t size   = arrType->getSize();
        ir::Type*   baseTy = arrType->getBaseType()->toIr(builder);

        // Range:
        // [i, ch] : enumerate(strLiteralExpr->getValue() | infinite_seq('\0'))
        //          | head(size)
        std::size_t i = 0;
        for (char ch : strLiteralExpr->getValue()) {
            if (i == size) break;
            ir::Value* currInitAddr =
                builder.CreateGEP(baseTy, allocAddr, {builder.getInt32(i)},
                                  "ptr.str." + std::to_string(i));
            builder.CreateStore(builder.getInt8(ch), currInitAddr);
            i++;
        }
        for (; i < size; i++) {
            ir::Value* currInitAddr =
                builder.CreateGEP(baseTy, allocAddr, {builder.getInt32(i)},
                                  "ptr.str." + std::to_string(i));
            builder.CreateStore(builder.getInt8(0), currInitAddr);
        }
    } else if (vd->isArray()) {
        auto* arrType = dynamic_cast<ArrayType*>(vd->getQualType().getType());
        ir::Type* baseTy = arrType->getBaseType()->toIr(builder);
        for (std::size_t i = 0; i < vd->init_size(); i++) {
            ir::Value* currInitAddr =
                builder.CreateGEP(baseTy, allocAddr, {builder.getInt32(i)},
                                  "ptr.arr." + std::to_string(i));
            Expr*      currInitExpr = vd->inits()[i];
            ir::Value* currInitVal =
                exprValueEvaluator.evalRValue(currInitExpr).value;
            builder.CreateStore(currInitVal, currInitAddr);
        }
    } else {
        if (vd->init_size() > 0) {
            Expr*      initExpr = vd->inits()[0];
            ir::Value* initVal  = exprValueEvaluator.evalRValue(initExpr).value;
            builder.CreateStore(initVal, allocAddr);
        } else {
            ir::Value* initVal = builder.getInt32(0);
            builder.CreateStore(initVal, allocAddr);
            // 由于没有 PHI, 上一行能避免 Men2Reg 优化错误
        }
    }

    declMap[vd] = allocAddr;
}

void IRGenWorker::visitFuncDecl(FuncDecl* fd) {
    ir::FunctionType* fTy = fd->getType()->toIr(builder);
    auto* f = ir::Function::Create(fTy, ir::GlobalValue::ExternalLinkage,
                                   std::string(fd->getName()), *module);
    // Set argument names
    auto argDeclIt = fd->param_begin();
    auto argValIt  = f->arg_begin();
    for (; argValIt != f->arg_end(); ++argValIt, ++argDeclIt) {
        argValIt->setName(std::string((*argDeclIt)->getName()));
    }

    declMap[fd] = f;  // The function itself should be seen in its block.

    if (Block* block = fd->getBlock()) {  // has implementation
        auto* entryBB =
            ir::BasicBlock::Create(builder.getContext(), "entry", f);
        builder.SetInsertPoint(entryBB);

        // Prepare arguments:
        //
        // `ir::Argument` is read only, but argument in C lang is mutable,
        // so we need to create a new alloca for each argument.
        auto argValIt  = f->arg_begin();
        auto argDeclIt = fd->param_begin();
        for (; argValIt != f->arg_end(); ++argValIt, ++argDeclIt) {
            ir::Argument& argVal  = *argValIt;
            VarDecl*      argDecl = *argDeclIt;
            ir::Value*    argAddr = builder.CreateEntryBlockAlloca(
                argVal.getType(), nullptr,
                "alloc.arg."s.append(argVal.getName()));
            builder.CreateStore(&argVal, argAddr);
            declMap[argDecl] = argAddr;
        }

        visitBlock(block);

        builder.SetInsertPoint(nullptr);
    }
}

void IRGenWorker::visitBlock(Block* b) {
    for (Stmt* s : *b) visitStmt(s);
}

void IRGenWorker::visitStmt(Stmt* s) {
    if (s == nullptr) return;  // Empty stmt
    if (auto* es = dynamic_cast<ExprStmt*>(s)) {
        visitStmt(es);
    } else if (auto* bs = dynamic_cast<BlockStmt*>(s)) {
        visitStmt(bs);
    } else if (auto* is = dynamic_cast<IfStmt*>(s)) {
        visitStmt(is);
    } else if (auto* ws = dynamic_cast<WhileStmt*>(s)) {
        visitStmt(ws);
    } else if (auto* ss = dynamic_cast<SwitchStmt*>(s)) {
        visitStmt(ss);
    } else if (auto* bs = dynamic_cast<BreakStmt*>(s)) {
        visitStmt(bs);
    } else if (auto* cs = dynamic_cast<ContinueStmt*>(s)) {
        visitStmt(cs);
    } else if (auto* rs = dynamic_cast<ReturnStmt*>(s)) {
        visitStmt(rs);
    } else if (auto* ds = dynamic_cast<DeclStmt*>(s)) {
        visitStmt(ds);
    } else if (auto* ps = dynamic_cast<PrintfStmt*>(s)) {
        visitStmt(ps);
    } else {
        UNREACHABLE();
    }
}

void IRGenWorker::visitStmt(ExprStmt* es) {
    for (Expr* expr : *es) {
        exprValueEvaluator.evalRValue(expr);
    }
}

void IRGenWorker::visitStmt(BlockStmt* bs) {
    Block* block = bs->getBlock();
    visitBlock(block);
}

void IRGenWorker::visitStmt(IfStmt* is) {
    Stmt* thenStmt = is->getThenStmt();
    Stmt* elseStmt = is->getElseStmt();

    ir::BasicBlock* endBB = ir::BasicBlock::Create(
        builder.getContext(), "end.block", builder.GetInsertBlock()->parent());
    ir::BasicBlock* thenBB = endBB;
    ir::BasicBlock* elseBB = endBB;
    if (thenStmt)
        thenBB = ir::BasicBlock::Create(builder.getContext(), "if.block",
                                        builder.GetInsertBlock()->parent());
    if (elseStmt)
        elseBB = ir::BasicBlock::Create(builder.getContext(), "else.block",
                                        builder.GetInsertBlock()->parent());

    exprValueEvaluator.evalCondition(is->getCond(), thenBB, elseBB);

    if (thenStmt) {
        // thenBB != endBB
        builder.SetInsertPoint(thenBB);
        visitStmt(thenStmt);
        builder.CreateBr(endBB);
    }
    if (elseStmt) {
        // elseBB != endBB
        builder.SetInsertPoint(elseBB);
        visitStmt(elseStmt);
        builder.CreateBr(endBB);
    }

    builder.SetInsertPoint(endBB);
}

void IRGenWorker::visitStmt(WhileStmt* ws) {
    Expr* cond = ws->getCond();
    Stmt* stmt = ws->getStmt();

    ir::BasicBlock* condBB = ir::BasicBlock::Create(
        builder.getContext(), "cond.block", builder.GetInsertBlock()->parent());
    ir::BasicBlock* endBB = ir::BasicBlock::Create(
        builder.getContext(), "end.block", builder.GetInsertBlock()->parent());
    ir::BasicBlock* loopBB = condBB;
    if (stmt)
        loopBB = ir::BasicBlock::Create(builder.getContext(), "loop.block",
                                        builder.GetInsertBlock()->parent());
    builder.CreateBr(condBB);
    builder.SetInsertPoint(condBB);
    exprValueEvaluator.evalCondition(cond, loopBB, endBB);

    if (stmt) {
        builder.SetInsertPoint(loopBB);
        continueTarget[ws] = condBB;
        breakTarget[ws]    = endBB;
        visitStmt(stmt);
        builder.CreateBr(condBB);
    }

    builder.SetInsertPoint(endBB);
}

void IRGenWorker::visitStmt(SwitchStmt* ss) {
    ir::Value*      expr = exprValueEvaluator.evalRValue(ss->getExpr()).value;
    ir::BasicBlock* entryBB  = builder.GetInsertBlock();
    ir::Function*   function = entryBB->parent();

    ir::BasicBlock* endBB =
        ir::BasicBlock::Create(builder.getContext(), "switch.end", function);
    breakTarget[ss] = endBB;

    ir::BasicBlock* defaultBB = nullptr;  // nullable

    ir::BasicBlock*                prevBranchBB   = nullptr;
    ir::BasicBlock*                prevCondBB     = nullptr;
    ir::BasicBlock*                prevCondTrueBB = nullptr;
    std::optional<CaseBranch::Tag> prevTag;
    for (CaseBranch* branch : *ss) {
        CaseBranch::Tag tag = branch->getTag();
        std::string     branchName;
        std::string     conditionName;
        if (tag.isDefault()) {
            branchName = "switch.default";
        } else {
            branchName =
                "switch." + std::to_string(tag.getCaseNumber()->getValue());
            conditionName = "switch.cond." +
                            std::to_string(tag.getCaseNumber()->getValue());
        }

        // Part 1: A chain of branch basic blocks.
        // Create new basic block for this branch.
        ir::BasicBlock* currentBranchBB =
            ir::BasicBlock::Create(builder.getContext(), branchName, function);

        // Jump directly from previous block if it is not the first block.
        if (prevBranchBB) {
            builder.SetInsertPoint(prevBranchBB);
            builder.CreateBr(currentBranchBB);
        }
        prevBranchBB = currentBranchBB;

        // Visit all its statements
        builder.SetInsertPoint(currentBranchBB);
        for (Stmt* stmt : *branch) visitStmt(stmt);

        // Part 2: A chain of condition comparison basic blocks.
        // In this chain, `default` branch would be skipped, since `default`
        // condition should be moved to the end of the comparison
        if (tag.isDefault()) {
            defaultBB = currentBranchBB;
        } else {
            ir::BasicBlock* currentCondBB;
            if (prevCondBB == nullptr) {
                // The first condition block. Reuse the entry block here.
                currentCondBB = entryBB;
            } else {
                // Create new basic block for previous condition comparison.
                currentCondBB = ir::BasicBlock::Create(builder.getContext(),
                                                       conditionName, function);
                builder.SetInsertPoint(prevCondBB);
                ir::ICmpInst* cmp = builder.CreateICmpEQ(
                    expr,
                    builder.getInt32(prevTag->getCaseNumber()->getValue()),
                    std::string(prevCondBB->getName()) + ".if");
                builder.CreateCondBr(cmp, prevCondTrueBB, currentCondBB);
            }

            prevCondBB     = currentCondBB;
            prevCondTrueBB = currentBranchBB;
            prevTag        = tag;
        }
    }
    // Tail of part 1 in the loop. The final branch basic block should jump to
    // end.
    builder.SetInsertPoint(prevBranchBB);
    builder.CreateBr(endBB);

    // Tail of part 2 in the loop. We need to create basic block for the last
    // condition.
    builder.SetInsertPoint(prevCondBB);
    ir::ICmpInst* cmp = builder.CreateICmpEQ(
        expr, builder.getInt32(prevTag->getCaseNumber()->getValue()),
        std::string(prevCondBB->getName()) + ".if");
    builder.CreateCondBr(cmp, prevCondTrueBB, defaultBB ? defaultBB : endBB);

    builder.SetInsertPoint(endBB);
}

void IRGenWorker::visitStmt(BreakStmt* bs) {
    Stmt*           breakScope = NOT_NULL(bs->getTargetScope());
    ir::BasicBlock* breakBB    = breakTarget.at(breakScope);
    builder.CreateBr(breakBB);
}

void IRGenWorker::visitStmt(ContinueStmt* cs) {
    Stmt*           continueScope = NOT_NULL(cs->getTargetScope());
    ir::BasicBlock* continueBB    = continueTarget.at(continueScope);
    builder.CreateBr(continueBB);
}

void IRGenWorker::visitStmt(ReturnStmt* rs) {
    if (Expr* retExpr = rs->getReturnExpr()) {
        ir::Value* retVal = exprValueEvaluator.evalRValue(retExpr).value;
        builder.CreateRet(retVal);
    } else {
        builder.CreateRetVoid();
    }
}

void IRGenWorker::visitStmt(DeclStmt* ds) {
    for (Decl* decl : *ds) {
        VarDecl* vd = NOT_NULL(dynamic_cast<VarDecl*>(decl));
        if (vd->isStatic())
            visitGlobalVarDecl(
                vd,
                "static." +
                    std::string{builder.GetInsertBlock()->parent()->getName()});
        else
            visitLocalVarDecl(vd);
    }
}

void IRGenWorker::visitStmt(PrintfStmt* ps) {
    auto getPutFuncName = [](PrintfStmt::Identifier id) {
        using namespace std::string_view_literals;
        switch (id) {
            case PrintfStmt::D:
                return "put_int"sv;
            case PrintfStmt::S:
                return "put_string"sv;
            case PrintfStmt::C:
                return "put_char"sv;
        }
        UNREACHABLE();
    };

    // Calculate param expression in advance.
    std::vector<ir::Value*> params;
    for (auto [_, param] : *ps) {
        params.push_back(exprValueEvaluator.evalRValue(param).value);
    }

    for (std::size_t i = 0; i < ps->size(); i++) {
        auto [id, _]          = ps->at(i);
        ir::Value*    value   = params[i];
        ir::Function* putFunc = module->getFunction(getPutFuncName(id));
        builder.CreateCall(putFunc->getFunctionType(), putFunc, {value},
                           "printf.call."s + std::to_string(i));
    }
}

unique_ptr<ir::Module> sysy::IRGenerator::operator()(CompUnit* cu) {
    IRGenWorker worker(context);
    return worker(cu);
}
