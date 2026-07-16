#pragma once

#include <initializer_list>
#include <stack>

#include "ast_node.hpp"
#include "AstContext.hpp"
#include "grammer.hpp"
#include "symbol_table.hpp"
#include "util/iterator_transform.hpp"

class CSTVisitor {
   public:
    CSTVisitor(const CSTNode& node, AstContext& astContext)
        : node(node), ctx(astContext) {};

    CSTVisitor(const CSTVisitor&)            = delete;
    CSTVisitor& operator=(const CSTVisitor&) = delete;

    CompUnit* operator()() { return visitCompUnit(node); }

   private:
    struct VarDeclGenerator {
        CSTVisitor* visitor;
        bool        isConst, isStatic;
        Type*       type;

        using DefRange = CSTNode::CSTNodeEqualRange;
        DefRange defRange;

        struct iterator
            : iterator_transform<iterator, DefRange::iterator, VarDecl> {
            iterator(VarDeclGenerator* gen, DefRange::iterator base_iter)
                : iterator_transform(base_iter), g(gen) {}
            VarDecl& transform(const CSTNode& def) {
                return *g->visitor->tansformVarDecl(def, g->isConst,
                                                    g->isStatic, g->type);
            }
            VarDeclGenerator* g;
        };

        iterator begin() { return {this, defRange.begin()}; }
        iterator end() { return {this, defRange.end()}; }
    };
    VarDecl* tansformVarDecl(const CSTNode& def, bool isConst, bool isStatic,
                             Type* type);  // used in VarDeclGenerator

    CompUnit*        visitCompUnit(const CSTNode&);
    FuncDecl*        visitFuncDecl(const CSTNode&);
    VarDeclGenerator visitVarDecl(const CSTNode&);
    Block*           visitBlock(const CSTNode&);
    Stmt*            visitStmt(const CSTNode&);
    Stmt*            visitAssignStmt(const CSTNode&);
    Stmt*            visitExpStmt(const CSTNode&);
    Stmt*            visitBlockStmt(const CSTNode&);
    Stmt*            visitIfStmt(const CSTNode&);
    Stmt*            visitWhileStmt(const CSTNode&);
    Stmt*            visitSwitchStmt(const CSTNode&);
    Stmt*            visitReturnStmt(const CSTNode&);
    Stmt*            visitBreakStmt(const CSTNode&);
    Stmt*            visitContinueStmt(const CSTNode&);
    Stmt*            visitPrintfStmt(const CSTNode&);
    CaseBranch*      visitCaseBranch(const CSTNode&);
    Exp*             visitExp(const CSTNode&);
    Exp*             visitCond(const CSTNode&);
    Exp*             visitLVal(const CSTNode&);
    Exp*             visitPrimaryExp(const CSTNode&);
    Exp*             visitUnaryExp(const CSTNode&);
    Exp*             visitMulExp(const CSTNode&);
    Exp*             visitAddExp(const CSTNode&);
    Exp*             visitRelExp(const CSTNode&);
    Exp*             visitEqExp(const CSTNode&);
    Exp*             visitLandExp(const CSTNode&);
    Exp*             visitLorExp(const CSTNode&);
    Token            visitNumber(const CSTNode&);
    Type*            visitBType(const CSTNode&);

    // Helper function
    Exp* visitBinExp(const CSTNode&,
                     Exp* (CSTVisitor::*visitParentCallback)(const CSTNode&));

    void      DefineBuiltinDecl(CompUnit*);
    FuncDecl* BuildBuiltinFuncDecl(std::string_view funcName, Type* returnType,
                                   std::initializer_list<Type*> paramsType);

    bool  RegistSymbol(Token identifier, Decl* decl);
    Decl* FindDecl(Token identifier);
    void  EnterScope() { symTab.push_scope(); }
    void  PopScope() { symTab.pop_scope(); }

   private:
    const CSTNode&     node;
    AstContext&        ctx;
    SymbolTable<Decl*> symTab;

    std::stack<Stmt*> breakableScope;
    std::stack<Stmt*> continuableScope;
};
