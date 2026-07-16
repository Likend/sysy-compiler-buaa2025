#pragma once

#include <memory>
#include <unordered_map>

#include "ast_node.hpp"
#include "ExprEvaluator.hpp"
#include "ir/BasicBlock.hpp"
#include "ir/GlobalValue.hpp"
#include "ir/IRBuilder.hpp"
#include "ir/LLVMContext.hpp"
#include "ir/Value.hpp"

class IRGenerator {
   public:
    IRGenerator(ir::LLVMContext& context) : context(context) {}

    std::unique_ptr<ir::Module> operator()(CompUnit*);

   private:
    void visitCompUnit(CompUnit*);
    void visitGlobalVarDecl(VarDecl*);
    void visitLocalVarDecl(VarDecl*);
    void visitFuncDecl(FuncDecl*);
    void visitBlock(Block*);
    void visitStmt(Stmt*);
    void visitStmt(ExpStmt*);
    void visitStmt(BlockStmt*);
    void visitStmt(IfStmt*);
    void visitStmt(WhileStmt*);
    void visitStmt(SwitchStmt*);
    void visitStmt(BreakStmt*);
    void visitStmt(ContinueStmt*);
    void visitStmt(ReturnStmt*);
    void visitStmt(DeclStmt*);

    ir::Constant* PrepareGlobalArrayInitializer(VarDecl*, ir::Type* allocTy,
                                                ir::GlobalVariable* allocAddr);
    ir::Constant* PrepareGlobalVarInitializer(VarDecl*, ir::Type* allocTy,
                                              ir::GlobalVariable* allocAddr);

    ir::LLVMContext&            context;
    std::unique_ptr<ir::Module> module;
    ir::IRBuilder               builder{context};

    ir::Function*   initGlobalFunc = nullptr;
    ir::BasicBlock* initGlobalBB   = nullptr;

    std::unordered_map<Decl*, ir::Value*>      declMap{};
    std::unordered_map<Stmt*, ir::BasicBlock*> breakTarget{};
    std::unordered_map<Stmt*, ir::BasicBlock*> continueTarget{};

    ExprConstEvaluator exprConstEvaluator{};
    ExprValueEvaluator exprValueEvaluator{declMap, builder};
};
