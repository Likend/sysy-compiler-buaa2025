#include "CSTVisitor.hpp"

#include <memory>
#include <sstream>
#include <stack>
#include <string_view>
#include <variant>

#include "sysy/ASTContext.hpp"
#include "sysy/ASTNode.hpp"
#include "sysy/Error.hpp"
#include "sysy/Grammer.hpp"
#include "sysy/SymbolTable.hpp"
#include "sysy/Token.hpp"
#include "sysy/Type.hpp"
#include "util/assert.hpp"
#include "util/lambda_overload.hpp"

using namespace sysy;

#define UNEXPECTED_TYPE(type) \
    assert_throw(ANNOTATE_LOCATION, "Unexpected type:", (type));

#define ASSERT_AST_TYPE(t, node)                                      \
    do {                                                              \
        if ((node).type != CSTNode::Type::t) {                        \
            assert_throw(ANNOTATE_LOCATION,                           \
                         "Assert type of [" #node "] failed! Expect", \
                         CSTNode::Type::t, "get", (node).type);       \
        }                                                             \
    } while (0)

#define ASSERT_TOKEN_TYPE(t, token)                                   \
    do {                                                              \
        if ((token).type != Token::Type::t) {                         \
            assert_throw(ANNOTATE_LOCATION,                           \
                         "Assert type of [" #token "] failed!Expect", \
                         Token::Type::t, "get", (token).type);        \
        }                                                             \
    } while (0)

namespace {
class CSTVisitWorker {
   public:
    CSTVisitWorker(ASTContext& astContext) : ctx(astContext) {};

    CSTVisitWorker(const CSTVisitWorker&)            = delete;
    CSTVisitWorker& operator=(const CSTVisitWorker&) = delete;

    CompUnit* operator()(const CSTNode& node) { return visitCompUnit(node); }

   private:
    struct VarDeclGenerator {
        CSTVisitWorker* visitor;
        bool            isConst, isStatic;
        QualType        type;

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
                             QualType type);  // used in VarDeclGenerator

    CompUnit*        visitCompUnit(const CSTNode&);
    FuncDecl*        visitFuncDecl(const CSTNode&);
    VarDeclGenerator visitVarDecl(const CSTNode&);
    Block*           visitBlock(const CSTNode&);
    Stmt*            visitStmt(const CSTNode&);
    Stmt*            visitAssignStmt(const CSTNode&);
    Stmt*            visitExprStmt(const CSTNode&);
    Stmt*            visitBlockStmt(const CSTNode&);
    Stmt*            visitIfStmt(const CSTNode&);
    Stmt*            visitWhileStmt(const CSTNode&);
    Stmt*            visitSwitchStmt(const CSTNode&);
    Stmt*            visitReturnStmt(const CSTNode&);
    Stmt*            visitBreakStmt(const CSTNode&);
    Stmt*            visitContinueStmt(const CSTNode&);
    Stmt*            visitPrintfStmt(const CSTNode&);
    CaseBranch*      visitCaseBranch(const CSTNode&);
    Expr*            visitExpr(const CSTNode&);
    Expr*            visitCond(const CSTNode&);
    Expr*            visitLVal(const CSTNode&);
    Expr*            visitPrimaryExpr(const CSTNode&);
    Expr*            visitUnaryExpr(const CSTNode&);
    Expr*            visitMulExpr(const CSTNode&);
    Expr*            visitAddExpr(const CSTNode&);
    Expr*            visitRelExpr(const CSTNode&);
    Expr*            visitEqExpr(const CSTNode&);
    Expr*            visitLandExpr(const CSTNode&);
    Expr*            visitLorExpr(const CSTNode&);
    IntLiteralExpr*  visitNumber(const CSTNode&);
    Type*            visitBType(const CSTNode&);

    Expr* LValDecay(Expr*);

    // Helper function
    Expr* visitBinExpr(
        const CSTNode&,
        Expr* (CSTVisitWorker::*visitParentCallback)(const CSTNode&));

    void      DefineBuiltinDecl(CompUnit*);
    FuncDecl* BuildBuiltinFuncDecl(std::string_view funcName, Type* returnType,
                                   std::initializer_list<Type*> paramsType);

    bool RegistSymbol(Token identifier, Decl* decl);
    /// Find declaration in symbol table and report error if the identifier is
    /// undefined. The return value can be nullable, and null value means the
    /// ideifier is undefined.
    Decl* FindDecl(Token identifier);
    void  EnterScope() { symTab.push_scope(); }
    void  PopScope() { symTab.pop_scope(); }

   private:
    ASTContext&        ctx;
    SymbolTable<Decl*> symTab;

    FuncDecl* currentFunc = nullptr;

    std::stack<Stmt*> breakableScope;
    std::stack<Stmt*> continuableScope;

    FuncDecl* builtinPutStr;
    FuncDecl* builtinPutChar;
    FuncDecl* builtinPutInt;
};
}  // namespace

using CstNodePtr = std::unique_ptr<CSTNode>;

IntLiteralExpr* CSTVisitWorker::visitNumber(const CSTNode& node) {
    ASSERT_AST_TYPE(NUMBER, node);
    if (const Token* intcon = node.get(Token::Type::INTCON)) {
        return ctx.Make<IntLiteralExpr>(*intcon, Type::getIntType());
    } else if (const Token* charcon = node.get(Token::Type::CHARCON)) {
        return ctx.Make<IntLiteralExpr>(*charcon, Type::getCharType());
    } else {
        UNREACHABLE();
    }
}

Type* CSTVisitWorker::visitBType(const CSTNode& node) {
    if (node.get(Token::Type::INTTK)) {
        return Type::getIntType();
    } else if (node.get(Token::Type::CHARTK)) {
        return Type::getCharType();
    } else {
        UNREACHABLE();
    }
}

// 基本表达式
// PrimaryExpr -> '(' Expr ')' | LVal | Number
Expr* CSTVisitWorker::visitPrimaryExpr(const CSTNode& node) {
    ASSERT_AST_TYPE(PRIMARY_EXP, node);
    if (const CSTNode* exp = node.get(CSTNode::Type::EXP)) {
        return visitExpr(*exp);
    } else if (const CSTNode* lval = node.get(CSTNode::Type::L_VAL)) {
        Expr* e = visitLVal(*lval);
        e       = LValDecay(e);
        return e;
    } else if (const CSTNode* number = node.get(CSTNode::Type::NUMBER)) {
        return visitNumber(*number);
    } else {
        UNREACHABLE();
    }
}

// 一元表达式
// UnaryExpr -> PrimaryExpr | Ident '(' [FuncRParams] ')' | UnaryOp UnaryExpr
//              | '(' BType ')' UnaryExpr
// FuncRParams -> Expr { ',' Expr }
// UnaryOp -> '+' | '−' | '!'
Expr* CSTVisitWorker::visitUnaryExpr(const CSTNode& node) {
    ASSERT_AST_TYPE(UNARY_EXP, node);
    if (const CSTNode* primaryExpr = node.get(CSTNode::Type::PRIMARY_EXP)) {
        return visitPrimaryExpr(*primaryExpr);
    } else if (const Token* ident = node.get(Token::Type::IDENFR)) {
        auto* funcDeclRef = ctx.Make<DeclRefExpr>(*ident);
        funcDeclRef->LinkDecl(FindDecl(*ident));
        Expr* funcPointer;
        if (dynamic_cast<PointerType*>(funcDeclRef->getType()) == nullptr) {
            funcPointer = ctx.Make<CastExpr>(
                funcDeclRef, PointerType::get(funcDeclRef->getQualType()),
                CastExpr::FunctionToPointerDecay);
        } else {
            funcPointer = funcDeclRef;
        }

        auto* funcCallExpr = ctx.Make<FuncCallExpr>(funcPointer);
        // 处理函数参数
        if (const CSTNode* funcRParams =
                node.get(CSTNode::Type::FUNC_RPARAMS)) {
            for (const CSTNode& exp :
                 funcRParams->equal_range(CSTNode::Type::EXP)) {
                Expr* arg = visitExpr(exp);
                if (auto* aty = dynamic_cast<ArrayType*>(arg->getType())) {
                    arg = ctx.Make<CastExpr>(arg, aty->decayToPointerType(),
                                             CastExpr::ArrayToPointerDecay);
                }
                funcCallExpr->params_push_back(arg);
            }
        }
        funcCallExpr->EndParams();
        return funcCallExpr;
    } else if (const CSTNode* op = node.get(CSTNode::Type::UNARY_OP)) {
        const auto&    opToken   = std::get<Token>(*op->begin());
        const CSTNode& unaryExpr = node[CSTNode::Type::UNARY_EXP];
        return ctx.Make<UnaryOpExpr>(opToken, visitUnaryExpr(unaryExpr));
    } else {
        const CSTNode& unaryExprNode = node[CSTNode::Type::UNARY_EXP];
        Expr*          unaryExpr     = visitUnaryExpr(unaryExprNode);
        Type*          targetType    = visitBType(node);
        Expr*          castExpr =
            ctx.Make<CastExpr>(unaryExpr, targetType, CastExpr::IntegralCast);
        return castExpr;
    }
}

// 左值表达式
// LVal -> Ident ['[' Expr ']']
Expr* CSTVisitWorker::visitLVal(const CSTNode& node) {
    ASSERT_AST_TYPE(L_VAL, node);

    Token ident   = node[Token::Type::IDENFR];
    auto* decl    = FindDecl(ident);
    auto* refExpr = ctx.Make<DeclRefExpr>(ident);
    refExpr->LinkDecl(decl);
    Expr* expr = refExpr;

    if (const CSTNode* exprNode = node.get(CSTNode::Type::EXP)) {
        Token lbrackToken = node[Token::Type::LBRACK];

        expr = LValDecay(expr);
        expr =
            ctx.Make<ArrayAccessExpr>(lbrackToken, expr, visitExpr(*exprNode));
    }
    return expr;
}

Expr* CSTVisitWorker::LValDecay(Expr* expr) {
    if (auto* arrayTy = dynamic_cast<ArrayType*>(expr->getType())) {
        return ctx.Make<CastExpr>(expr, arrayTy->decayToPointerType(),
                                  CastExpr::ArrayToPointerDecay);
    } else {
        return ctx.Make<CastExpr>(expr, expr->getQualType(),
                                  CastExpr::LValueToRValue);
    }
}

Expr* CSTVisitWorker::visitBinExpr(
    const CSTNode& node,
    Expr* (CSTVisitWorker::*visitParentCallback)(const CSTNode&)) {
    auto it = node.begin();

    const auto& child = std::get<CstNodePtr>(*it);
    ++it;

    Expr* exp = (this->*visitParentCallback)(*child);
    while (it != node.end()) {
        const auto& op = std::get<Token>(*it);
        ++it;

        const auto& child = std::get<CstNodePtr>(*it);
        ++it;
        Expr* other = (this->*visitParentCallback)(*child);
        exp         = ctx.Make<BinaryOpExpr>(op, exp, other);
    }
    return exp;
}

Expr* CSTVisitWorker::visitMulExpr(const CSTNode& node) {
    ASSERT_AST_TYPE(MUL_EXP, node);
    return visitBinExpr(node, &CSTVisitWorker::visitUnaryExpr);
}

Expr* CSTVisitWorker::visitAddExpr(const CSTNode& node) {
    ASSERT_AST_TYPE(ADD_EXP, node);
    return visitBinExpr(node, &CSTVisitWorker::visitMulExpr);
}

Expr* CSTVisitWorker::visitRelExpr(const CSTNode& node) {
    ASSERT_AST_TYPE(REL_EXP, node);
    return visitBinExpr(node, &CSTVisitWorker::visitAddExpr);
}

Expr* CSTVisitWorker::visitEqExpr(const CSTNode& node) {
    ASSERT_AST_TYPE(EQ_EXP, node);
    return visitBinExpr(node, &CSTVisitWorker::visitRelExpr);
}

Expr* CSTVisitWorker::visitLandExpr(const CSTNode& node) {
    ASSERT_AST_TYPE(LAND_EXP, node);
    return visitBinExpr(node, &CSTVisitWorker::visitEqExpr);
}

Expr* CSTVisitWorker::visitLorExpr(const CSTNode& node) {
    ASSERT_AST_TYPE(LOR_EXP, node);
    return visitBinExpr(node, &CSTVisitWorker::visitLandExpr);
}

Expr* CSTVisitWorker::visitExpr(const CSTNode& node) {
    if (node.type != CSTNode::Type::EXP &&
        node.type != CSTNode::Type::CONST_EXP) {
        UNEXPECTED_TYPE(node.type);
    }

    const CSTNode& addExpr = node[CSTNode::Type::ADD_EXP];
    return visitAddExpr(addExpr);
}

Expr* CSTVisitWorker::visitCond(const CSTNode& node) {
    ASSERT_AST_TYPE(COND, node);
    const CSTNode& lorExpr = node[CSTNode::Type::LOR_EXP];
    return visitLorExpr(lorExpr);
}

// 语句 Stmt -> LVal '=' Expr ';'
//             | [Expr] ';'
//             | Block
//             | 'if' '(' Cond ')' Stmt [ 'else' Stmt ]
//             | 'while' '(' Cond ')' Stmt
//             | 'switch' '(' Expr ')' '{' { CaseStmt } '}'
//             | 'break' ';'
//             | 'continue' ';'
//             | 'return' [Expr] ';'
//             | 'printf''('StringConst {','Expr}')'';'
Stmt* CSTVisitWorker::visitStmt(const CSTNode& node) {
    ASSERT_AST_TYPE(STMT, node);

    auto invokeNodeChild = [&](const CstNodePtr& firstNode) -> Stmt* {
        switch (firstNode.get()->type) {
            case CSTNode::Type::L_VAL:
                return visitAssignStmt(node);
            case CSTNode::Type::EXP:
                return visitExprStmt(node);
            case CSTNode::Type::BLOCK:
                return visitBlockStmt(node);
            default:
                UNEXPECTED_TYPE(firstNode.get()->type);
        }
    };

    auto invokeTokenChild = [&](const Token& firstToken) -> Stmt* {
        switch (firstToken.getInferType()) {
            case Token::Type::SEMICN:
                return nullptr;
            case Token::Type::IFTK:
                return visitIfStmt(node);
            case Token::Type::WHILETK:
                return visitWhileStmt(node);
            case Token::Type::SWITCHTK:
                return visitSwitchStmt(node);
            case Token::Type::BREAKTK:
                return visitBreakStmt(node);
            case Token::Type::CONTINUETK:
                return visitContinueStmt(node);
            case Token::Type::RETURNTK:
                return visitReturnStmt(node);
            case Token::Type::PRINTFTK:
                return visitPrintfStmt(node);
            default:
                UNEXPECTED_TYPE(firstToken.getInferType());
        }
    };

    return std::visit(overloaded{invokeNodeChild, invokeTokenChild},
                      *node.begin());
}

Stmt* CSTVisitWorker::visitAssignStmt(const CSTNode& node) {
    Token          assignToken = node[Token::Type::ASSIGN];
    const CSTNode& lvalNode    = node[CSTNode::Type::L_VAL];
    const CSTNode& expNode     = node[CSTNode::Type::EXP];
    Expr*          lhsExpr     = visitLVal(lvalNode);
    Expr*          rhsExpr     = visitExpr(expNode);
    Expr* assignExpr = ctx.Make<BinaryOpExpr>(assignToken, lhsExpr, rhsExpr);
    return ctx.Make<ExprStmt>(assignExpr);
}

Stmt* CSTVisitWorker::visitExprStmt(const CSTNode& node) {
    const auto& expNode = std::get<CstNodePtr>(*node.begin());
    return ctx.Make<ExprStmt>(visitExpr(*expNode));
}

Stmt* CSTVisitWorker::visitBlockStmt(const CSTNode& node) {
    EnterScope();
    const auto& blockNode = std::get<CstNodePtr>(*node.begin());
    Block*      block     = visitBlock(*blockNode);
    PopScope();
    return ctx.Make<BlockStmt>(block);
}

// 'if' '(' Cond ')' Stmt [ 'else' Stmt ]
Stmt* CSTVisitWorker::visitIfStmt(const CSTNode& node) {
    Token ifToken = node[Token::Type::IFTK];

    const CSTNode& condNode = node[CSTNode::Type::COND];
    Expr*          cond     = visitCond(condNode);

    auto stmtRange = node.equal_range(CSTNode::Type::STMT);

    auto stmtIt = stmtRange.begin();
    ASSERT(stmtIt != stmtRange.end());
    Stmt* ifStmt = visitStmt(*stmtIt);
    ++stmtIt;

    Stmt* elseStmt = nullptr;
    if (stmtIt != stmtRange.end()) {
        elseStmt = visitStmt(*stmtIt);
    }

    return ctx.Make<IfStmt>(ifToken, cond, ifStmt, elseStmt);
}

// 'while' '(' Cond ')' Stmt
Stmt* CSTVisitWorker::visitWhileStmt(const CSTNode& node) {
    Token whileToken = node[Token::Type::WHILETK];

    const CSTNode& condNode = node[CSTNode::Type::COND];
    const CSTNode& stmtNode = node[CSTNode::Type::STMT];

    Expr* cond      = visitCond(condNode);
    auto* whileStmt = ctx.Make<WhileStmt>(whileToken, cond);

    breakableScope.push(whileStmt);
    continuableScope.push(whileStmt);
    Stmt* stmt = visitStmt(stmtNode);
    breakableScope.pop();
    continuableScope.pop();

    whileStmt->setStmt(stmt);
    return whileStmt;
}

// 'switch' '(' Expr ')' '{' { CaseStmt } '}'
Stmt* CSTVisitWorker::visitSwitchStmt(const CSTNode& node) {
    Token switchToken = node[Token::Type::SWITCHTK];

    const CSTNode& exprNode   = node[CSTNode::Type::EXP];
    Expr*          expr       = visitExpr(exprNode);
    auto*          switchStmt = ctx.Make<SwitchStmt>(switchToken, expr);

    breakableScope.push(switchStmt);
    auto caseRange = node.equal_range(CSTNode::Type::CASE_STMT);
    for (const auto& caseNode : caseRange) {
        switchStmt->push_back(visitCaseBranch(caseNode));
    }
    breakableScope.pop();
    return switchStmt;
}

//  CaseStmt -> 'case' Number ':' { Stmt } | 'default' ':' { Stmt }
CaseBranch* CSTVisitWorker::visitCaseBranch(const CSTNode& node) {
    const auto& tagToken = std::get<Token>(*node.begin());
    if (tagToken.getInferType() != Token::Type::CASETK &&
        tagToken.getInferType() != Token::Type::DEFAULTTK) {
        UNEXPECTED_TYPE(tagToken.getInferType());
    }

    ASSERT_AST_TYPE(CASE_STMT, node);
    CaseBranch::Tag tag = CaseBranch::Default{};
    if (const CSTNode* numberNode = node.get(CSTNode::Type::NUMBER)) {
        tag = CaseBranch::Case{visitNumber(*numberNode)};
    }

    auto* caseBranch = ctx.Make<CaseBranch>(tagToken, tag);
    for (const auto& stmtNode : node.equal_range(CSTNode::Type::STMT)) {
        Stmt* stmt = visitStmt(stmtNode);
        if (stmt) caseBranch->push_back(stmt);
    }
    return caseBranch;
}

// 'return' [Expr] ';'
Stmt* CSTVisitWorker::visitReturnStmt(const CSTNode& node) {
    Token returnToken = node[Token::Type::RETURNTK];

    Expr* exp = nullptr;
    if (const CSTNode* expNode = node.get(CSTNode::Type::EXP)) {
        exp = visitExpr(*expNode);

        Type* returnExpectedType =
            NOT_NULL(currentFunc)->getReturnType().getType();
        Type* returnActualType = exp->getType();

        if (returnExpectedType->isVoidType()) {
            reportError(sysy::ErrorInfo::Type::RETURN_MISMATCH, returnToken,
                        "Void function should not return a value");
        } else if (returnExpectedType != returnActualType) {
            std::stringstream ss;
            ss << "Return type " << returnActualType
               << " does not match declaration " << returnExpectedType;
            reportError(sysy::ErrorInfo::Type::TYPECHECK_RETURN, returnToken,
                        ss.str());
        }
    }

    return ctx.Make<ReturnStmt>(returnToken, exp);
}

// 'break' ';'
Stmt* CSTVisitWorker::visitBreakStmt(const CSTNode& node) {
    Token breakToken = node[Token::Type::BREAKTK];
    auto* stmt       = ctx.Make<BreakStmt>(breakToken);
    if (breakableScope.empty()) {
        reportError(sysy::ErrorInfo::Type::BREAK_CONTINUE_OUT_OF_LOOP,
                    breakToken,
                    "'break' statement not in loop or switch statement");
    } else {
        stmt->setTargetScope(breakableScope.top());
    }
    return stmt;
}

// 'continue' ';'
Stmt* CSTVisitWorker::visitContinueStmt(const CSTNode& node) {
    Token continueToken = node[Token::Type::CONTINUETK];
    auto* stmt          = ctx.Make<ContinueStmt>(continueToken);
    if (continuableScope.empty()) {
        reportError(ErrorInfo::Type::BREAK_CONTINUE_OUT_OF_LOOP, continueToken,
                    "'continue' statement not in loop statement");
    } else {
        stmt->setTargetScope(continuableScope.top());
    }
    return stmt;
}

// 'printf''('StringConst {','Expr}')'';'
Stmt* CSTVisitWorker::visitPrintfStmt(const CSTNode& node) {
    Token printfToken = node[Token::Type::PRINTFTK];
    Token strcon      = node[Token::Type::STRCON];

    auto* ret = ctx.Make<ExprStmt>(printfToken);

    auto emitCall = [&](FuncDecl* fd, Expr* expr) {
        auto* funcRef = ctx.Make<DeclRefExpr>(fd->getKeywordToken());
        funcRef->LinkDecl(fd);
        auto* funcPointer = ctx.Make<CastExpr>(
            funcRef, PointerType::get(funcRef->getQualType()),
            CastExpr::FunctionToPointerDecay);
        auto* callExpr = ctx.Make<FuncCallExpr>(funcPointer);
        if (auto* aTy = dynamic_cast<ArrayType*>(expr->getType())) {
            expr = ctx.Make<CastExpr>(expr, aTy->decayToPointerType(),
                                      CastExpr::ArrayToPointerDecay);
        }
        callExpr->params_push_back(expr);
        callExpr->EndParams();
        ret->push_back(callExpr);
    };

    std::string strLiteral = strcon.evaluateStrLiteral();
    std::string buffer;

    auto expRange = node.equal_range(CSTNode::Type::EXP);
    auto expIt    = expRange.begin();

    auto getExpr = [&]() -> Expr* {
        if (expIt == expRange.end()) return nullptr;
        return visitExpr(*(expIt++));
    };

    bool isMissingArgument = false;

    auto strIt = strLiteral.begin();
    while (strIt != strLiteral.end()) {
        char c = *strIt++;
        if (c != '%') {
            buffer.push_back(c);
            continue;
        }
        // c == '%'
        if (!buffer.empty()) {
            auto* str = ctx.Make<StringLiteralExpr>(strcon, std::move(buffer));
            buffer.clear();  // buffer consumed
            emitCall(builtinPutStr, str);
        }

        if (strIt == strLiteral.end()) {
            reportError(ErrorInfo::Type::PRINTF_INCOMPLETE_SPECIFIER, strcon,
                        "Incomplete format specifier");
            goto end;
        }

        char      op = *strIt++;
        FuncDecl* func;
        switch (op) {
            case 'd':
                func = builtinPutInt;
                break;
            case 'c':
                func = builtinPutChar;
                break;
            case 's':
                func = builtinPutStr;
                break;
            default:
                std::stringstream ss;
                ss << "Invalid conversion specifier '" << op << '\'';
                reportError(ErrorInfo::Type::PRINTF_INVALID_SPEDIFIER, strcon,
                            ss.str());
                continue;
        }
        Expr* exp = getExpr();
        if (exp == nullptr) {
            isMissingArgument = true;
        } else {
            emitCall(func, exp);
        }
    }
    if (!buffer.empty()) {
        auto* str = ctx.Make<StringLiteralExpr>(strcon, std::move(buffer));
        buffer.clear();  // buffer consumed
        emitCall(builtinPutStr, str);
    }
end:
    if (expIt != expRange.end()) {
        reportError(ErrorInfo::Type::PRINTF_EXTRA_ARGS, *expIt->firstToken(),
                    "Data argument not used by format string");
        do {
            visitExpr(*expIt);
            ++expIt;
        } while (expIt != expRange.end());
    }

    if (isMissingArgument) {
        reportError(ErrorInfo::Type::PRINTF_INSUFFICIENT_ARGS, printfToken,
                    "More '%' conversions than data arguments");
    }

    return ret;
}

// 语句块 Block -> '{' { Decl | Stmt } '}'
Block* CSTVisitWorker::visitBlock(const CSTNode& node) {
    auto  it          = node.begin();
    Token lbraceToken = std::get<Token>(*it);
    auto* block       = ctx.Make<Block>(lbraceToken);

    ++it;
    for (; it != node.end(); ++it) {
        if (const auto* itemNode = std::get_if<CstNodePtr>(&*it)) {
            switch ((*itemNode)->type) {
                // DECL is directly assign to CONST_DECL | VAR_DECL
                // case CSTNode::Type::DECL:
                case CSTNode::Type::CONST_DECL:
                case CSTNode::Type::VAR_DECL: {
                    Token firstToken = *NOT_NULL((*itemNode)->firstToken());
                    auto* declStmt   = ctx.Make<DeclStmt>(firstToken);
                    for (auto& varDecl : visitVarDecl(**itemNode)) {
                        declStmt->push_back(&varDecl);
                    }
                    block->push_back(declStmt);
                    break;
                }
                case CSTNode::Type::STMT: {
                    auto* stmt = visitStmt(**itemNode);
                    if (stmt) block->push_back(stmt);
                    break;
                }
                    DEFAULT_UNREACHABLE();
            }
        } else {
            break;
        }
    }

    return block;
}

// 常量声明
// ConstDecl -> 'const' BType ConstDef { ',' ConstDef } ';'
// 变量声明
// VarDecl -> [ 'static' ] BType VarDef { ',' VarDef } ';'
// 常量定义
// ConstDef -> Ident [ '[' ConstExpr ']' ] '=' ConstInitVal
// 变量定义
// VarDef -> Ident [ '[' ConstExpr ']' ] [ '=' InitVal ]
// 常量初值
// ConstInitVal -> ConstExpr | '{' [ ConstExpr { ',' ConstExpr } ] '}'
// 变量初值
// InitVal -> Expr | '{' [ Expr { ',' Expr } ] '}'
CSTVisitWorker::VarDeclGenerator CSTVisitWorker::visitVarDecl(
    const CSTNode& node) {
    if (node.type != CSTNode::Type::CONST_DECL &&
        node.type != CSTNode::Type::VAR_DECL) {
        UNEXPECTED_TYPE(node.type);
    }

    bool isConst  = (node.get(Token::Type::CONSTTK) != nullptr);
    bool isStatic = (node.get(Token::Type::STATICTK) != nullptr);

    QualType type = visitBType(node);
    if (isConst) type.addConst();

    auto defRange = node.equal_range(isConst ? CSTNode::Type::CONST_DEF
                                             : CSTNode::Type::VAR_DEF);
    return {/*visitor=*/this, isConst, isStatic, type, defRange};
    // VarDeclGenerator will call `CSTVisitWorker::tansformVarDecl` for each
    // `def` in `defRange`
    //
    // Equal to:
    // for (auto def : defRange) {
    //     co_await tansformVarDecl(def, isConst, isStatic, type);
    // }
}
VarDecl* CSTVisitWorker::tansformVarDecl(const CSTNode& def, bool isConst,
                                         bool isStatic, QualType type) {
    Token ident  = def[Token::Type::IDENFR];
    auto* varDef = ctx.Make<VarDecl>(type, ident);
    if (isConst) varDef->setConst();
    if (isStatic) varDef->setStatic();

    if (const auto* constExpr = def.get(CSTNode::Type::CONST_EXP)) {
        Expr* index = visitExpr(*constExpr);
        varDef->setArray(index);
    }

    if (const CSTNode* initValNode =
            def.get(isConst ? CSTNode::Type::CONST_INIT_VAL
                            : CSTNode::Type::INIT_VAL)) {
        auto initRange = initValNode->equal_range(
            isConst ? CSTNode::Type::CONST_EXP : CSTNode::Type::EXP);
        for (const auto& init : initRange) {
            varDef->init_push_back(visitExpr(init));
        }
        if (const Token* token = initValNode->get(Token::Type::STRCON)) {
            varDef->init_push_back(ctx.Make<StringLiteralExpr>(*token));
        }
    }
    RegistSymbol(ident, varDef);
    return varDef;
}

// 函数定义
// FuncDef -> FuncType Ident '(' [FuncFParams] ')' Block
// 主函数定义
// MainFuncDef -> 'int' 'main' '(' ')' Block
// FuncType -> BType | 'void'
// 函数形参表 FuncFParams -> FuncFParam { ',' FuncFParam }
// 函数形参 FuncFParam -> BType Ident ['[' ']']
FuncDecl* CSTVisitWorker::visitFuncDecl(const CSTNode& node) {
    if (node.type != CSTNode::Type::MAIN_FUNC_DEF &&
        node.type != CSTNode::Type::FUNC_DEF) {
        UNEXPECTED_TYPE(node.type);
    }

    // Parse return type
    Type* returnType;
    if (node.type == CSTNode::Type::MAIN_FUNC_DEF) {
        returnType = Type::getIntType();
    } else if (node.type == CSTNode::Type::FUNC_DEF) {
        const CSTNode& returnTypeNode = node[CSTNode::Type::FUNC_TYPE];
        if (returnTypeNode.get(Token::Type::VOIDTK)) {
            returnType = Type::getVoidType();
        } else {
            returnType = visitBType(returnTypeNode);
        }
    }

    // Parse identifier
    Token identifier;
    if (node.type == CSTNode::Type::MAIN_FUNC_DEF) {
        identifier = node[Token::Type::MAINTK];
    } else if (node.type == CSTNode::Type::FUNC_DEF) {
        identifier = node[Token::Type::IDENFR];
    }

    auto* funcDecl = ctx.Make<FuncDecl>(returnType, identifier);
    RegistSymbol(identifier, funcDecl);

    EnterScope();
    currentFunc = funcDecl;

    // Parse params
    if (const auto* params = node.get(CSTNode::Type::FUNC_PARAMS)) {
        for (const auto& param :
             params->equal_range(CSTNode::Type::FUNC_PARAM)) {
            Type* type      = visitBType(param);
            Token ident     = param[Token::Type::IDENFR];
            auto* paramDecl = ctx.Make<VarDecl>(type, ident);

            if (param.get(Token::Type::LBRACK) != nullptr)
                paramDecl->setPointer();

            funcDecl->params_push_back(paramDecl);
            RegistSymbol(ident, paramDecl);
        }
    }
    funcDecl->EndParams();

    // Parse block
    const CSTNode& blockNode = node[CSTNode::Type::BLOCK];
    Block*         block     = visitBlock(blockNode);
    funcDecl->setBlock(block);

    // Check return statement exist or not
    auto stmtIsReturn = [](Stmt* stmt) {
        return dynamic_cast<ReturnStmt*>(stmt) != nullptr;
    };
    if (block->empty() || !stmtIsReturn(block->back())) {
        if (!returnType->isVoidType()) {
            reportError(ErrorInfo::Type::MISSING_RETURN,
                        blockNode[Token::Type::RBRACE],
                        "Non-void function does not return a value");
        } else {
            block->push_back(
                ctx.Make<ReturnStmt>(Token{Token::Type::RETURNTK}));
        }
    }

    currentFunc = nullptr;
    PopScope();

    return funcDecl;
}

// 编译单元 CompUnit -> { ConstDecl | VarDecl | FuncDef | MainFuncDef }
CompUnit* CSTVisitWorker::visitCompUnit(const CSTNode& node) {
    ASSERT_AST_TYPE(COMP_UNIT, node);

    auto* compUnit = ctx.Make<CompUnit>(*node.firstToken());

    DefineBuiltinDecl(compUnit);

    for (const auto& child : node) {
        const auto& ptr = std::get<CstNodePtr>(child);
        switch (ptr->type) {
            case CSTNode::Type::FUNC_DEF:
            case CSTNode::Type::MAIN_FUNC_DEF:
                compUnit->push_back(visitFuncDecl(*ptr));
                break;
            case CSTNode::Type::CONST_DECL:
            case CSTNode::Type::VAR_DECL:
                for (auto& varDecl : visitVarDecl(*ptr)) {
                    compUnit->push_back(&varDecl);
                }
                break;
            default:
                UNEXPECTED_TYPE(ptr->type);
        }
    }

    return compUnit;
}

void CSTVisitWorker::DefineBuiltinDecl(CompUnit* cu) {
    Type* charPointer = PointerType::get(Type::getCharType());
    // int get_int();
    cu->push_back(BuildBuiltinFuncDecl("get_int", Type::getIntType(), {}));
    // char get_char();
    cu->push_back(BuildBuiltinFuncDecl("get_char", Type::getCharType(), {}));
    // void get_string(char* buffer, int max_len);
    cu->push_back(BuildBuiltinFuncDecl("get_string", Type::getVoidType(),
                                       {charPointer, Type::getIntType()}));
    // void put_int(int a);
    builtinPutInt = BuildBuiltinFuncDecl("put_int", Type::getVoidType(),
                                         {Type::getIntType()});
    cu->push_back(builtinPutInt);
    // void put_char(char a);
    builtinPutChar = BuildBuiltinFuncDecl("put_char", Type::getVoidType(),
                                          {Type::getCharType()});
    cu->push_back(builtinPutChar);
    // void put_string(char *str);
    builtinPutStr =
        BuildBuiltinFuncDecl("put_string", Type::getVoidType(), {charPointer});
    cu->push_back(builtinPutStr);
}

FuncDecl* CSTVisitWorker::BuildBuiltinFuncDecl(
    std::string_view funcName, Type* returnType,
    std::initializer_list<Type*> paramsType) {
    Token name{Token::Type::IDENFR, funcName};
    auto* fd = ctx.Make<FuncDecl>(returnType, name);
    for (Type* ty : paramsType) {
        auto* paramDecl = ctx.Make<VarDecl>(ty, Token{});
        fd->params_push_back(paramDecl);
    }
    fd->EndParams();
    symTab.try_add_symbol(funcName, fd);
    return fd;
}

bool CSTVisitWorker::RegistSymbol(Token identifier, Decl* decl) {
    if (symTab.exist_in_scope(identifier.content)) {
        std::stringstream ss;
        ss << "Redefinition of '" << identifier.content << '\'';
        reportError(ErrorInfo::Type::REDEFINED_IDENT, identifier, ss.str());
        return false;
    } else {
        symTab.try_add_symbol(identifier.content, decl);
        return true;
    }
}

Decl* CSTVisitWorker::FindDecl(Token identifier) {
    const auto* record = symTab.find(identifier.content);
    if (record) return record->attr;

    std::stringstream ss;
    ss << "Use of undeclared identifier '" << identifier.content << '\'';
    reportError(ErrorInfo::Type::UNDEFINED_IDENT, identifier, ss.str());
    return nullptr;
}

CompUnit* CSTVisitor::operator()(const CSTNode& node) {
    CSTVisitWorker worker(ctx);
    return worker(node);
}
