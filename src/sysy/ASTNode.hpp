#pragma once

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "sysy/Token.hpp"
#include "sysy/Type.hpp"
#include "util/assert.hpp"
#include "util/iterator_range.hpp"
#include "util/scope_hash_set.hpp"

namespace sysy {
class AstNode {
   private:
    Token keyword;

   public:
    AstNode(Token keyword) : keyword(keyword) {}
    virtual ~AstNode() = default;

    AstNode(const AstNode&)            = delete;
    AstNode& operator=(const AstNode&) = default;

    Token getKeywordToken() const { return keyword; }
};

class Stmt;
class Decl;
class Expr : public AstNode {
    QualType type;

   public:
    Expr(Token keyword, QualType type = Type::getErrorType())
        : AstNode(keyword), type(type) {}

    QualType       getQualType() { return type; }
    const QualType getQualType() const { return type; }
    Type*          getType() const { return type.getType(); }

   protected:
    void setQualType(QualType type) { this->type = type; }
};

class CompUnit final : public AstNode, public std::vector<Decl*> {
   public:
    CompUnit(Token firstToken) : AstNode(firstToken) {}
};

class Block final : public AstNode, public std::vector<Stmt*> {
   public:
    Block(Token lbraceToken) : AstNode(lbraceToken) {}
};

class Decl : public AstNode {
    QualType type;

   public:
    Decl(Token identifier, QualType type = Type::getErrorType())
        : AstNode(identifier), type(type) {}

    Token            getIdentifier() const { return getKeywordToken(); }
    std::string_view getName() const { return getIdentifier().content; }
    QualType         getQualType() { return type; }
    const QualType   getQualType() const { return type; }
    Type*            getType() const { return type.getType(); }

   protected:
    void setQualType(QualType type) { this->type = type; }
};

class StringLiteralExpr;
class VarDecl final : public Decl {
   private:
    enum DeclFlags {
        DECL_CONST_FLAG = 0,
        DECL_STATIC_FLAG,
        DECL_INVALID_FLAG,
        DECL_FLAG_MAX
    };
    std::bitset<DECL_FLAG_MAX> flags;

    std::vector<Expr*> initLs;

   public:
    VarDecl(QualType type, Token identifier) : Decl(identifier, type) {}

    std::optional<std::size_t> getArraySize();

    bool isConst() const { return flags[DECL_CONST_FLAG]; }
    bool isStatic() const { return flags[DECL_STATIC_FLAG]; }
    bool isArray() const { return getQualType()->isArrayType(); }
    bool isPointer() const { return getQualType()->isPointerType(); }
    bool isInvalid() const { return flags[DECL_INVALID_FLAG]; }

    StringLiteralExpr* castToStringLiteralExpr() const;

    // TODO: remove, use const flag in QualType
    void setConst() { flags[DECL_CONST_FLAG] = true; }
    void setStatic() { flags[DECL_STATIC_FLAG] = true; }
    void setArray(Expr* arraySize);
    void setPointer();
    void setInvalid() { flags[DECL_INVALID_FLAG] = true; }

    using init_iterator       = decltype(initLs)::iterator;
    using const_init_iterator = decltype(initLs)::const_iterator;
    using init_range          = std::vector<Expr*>&;
    using const_init_range    = const std::vector<Expr*>&;

    // clang-format off
    init_iterator       init_begin()       { return initLs.begin(); }
    const_init_iterator init_begin() const { return initLs.begin(); }
    init_iterator       init_end()         { return initLs.end(); }
    const_init_iterator init_end()   const { return initLs.end(); }
    init_range          inits()            { return initLs; }
    const_init_range    inits()      const { return initLs; }
    bool                init_empty() const { return initLs.empty(); }
    std::size_t         init_size()  const { return initLs.size(); }
    // clang-format on

    void init_push_back(Expr* exp) { initLs.push_back(exp); }
};

class FuncDecl final : public Decl {
   private:
    std::vector<VarDecl*> paramsLs;
    Block*                block;  // nullable

   public:
    FuncDecl(QualType returnType, Token identifier, Block* block = nullptr)
        : Decl(identifier, returnType), block(block) {}

    FunctionType* getType() const {
        return NOT_NULL(
            dynamic_cast<FunctionType*>(Decl::getQualType().getType()));
    }
    QualType getReturnType() const { return getType()->getReturnType(); }
    bool     hasImplementation() const { return block != nullptr; }
    Block*   getBlock() const { return block; }  // nullable

    void setBlock(Block* block) { this->block = block; }

    using param_iterator       = decltype(paramsLs)::iterator;
    using const_param_iterator = decltype(paramsLs)::const_iterator;
    using params_range         = iterator_range<param_iterator>;
    using const_params_range   = iterator_range<const_param_iterator>;

    // clang-format off
    param_iterator       param_begin()       { return paramsLs.begin(); }
    const_param_iterator param_begin() const { return paramsLs.begin(); }
    param_iterator       param_end()         { return paramsLs.end(); }
    const_param_iterator param_end()   const { return paramsLs.end(); }
    params_range         params()            { return {param_begin(), param_end()}; }
    const_params_range   params()      const { return {param_begin(), param_end()}; }
    bool                 param_empty() const { return paramsLs.empty(); }
    // clang-format on

    void params_push_back(VarDecl* param) { paramsLs.push_back(param); }
    /// Build function type after params filled
    void EndParams();
};

class Stmt : public AstNode {
   public:
    Stmt(Token keyword) : AstNode(keyword) {}
};

class ExprStmt final : public Stmt, public std::vector<Expr*> {
   public:
    ExprStmt(Expr* expr)
        : Stmt(expr->getKeywordToken()), std::vector<Expr*>({expr}) {}
    ExprStmt(Token keyword) : Stmt(keyword) {}
};

class BlockStmt final : public Stmt {
    Block* block;

   public:
    BlockStmt(Block* block) : Stmt(block->getKeywordToken()), block(block) {}

    Block* getBlock() const { return block; }
};

class IfStmt final : public Stmt {
    Expr* cond;
    Stmt* thenStmt;  // nullable
    Stmt* elseStmt;  // nullable

   public:
    IfStmt(Token ifToken, Expr* ifCond, Stmt* thenStmt, Stmt* elseStmt)
        : Stmt(ifToken), cond(ifCond), thenStmt(thenStmt), elseStmt(elseStmt) {}

    Expr* getCond() const { return cond; }
    Stmt* getThenStmt() const { return thenStmt; }
    Stmt* getElseStmt() const { return elseStmt; }
};

class WhileStmt final : public Stmt {
    Expr* cond;
    Stmt* stmt = nullptr;  // nullable

   public:
    WhileStmt(Token whileToken, Expr* cond) : Stmt(whileToken), cond(cond) {}

    Expr* getCond() const { return cond; }
    Stmt* getStmt() const { return stmt; }
    void  setStmt(Stmt* stmt) { this->stmt = stmt; }
};

class IntLiteralExpr;
class CaseBranch final : public AstNode, public std::vector<Stmt*> {
   public:
    struct Case {
        IntLiteralExpr* number;  // Cannot be null
    };
    struct Default {};

    class Tag {
       private:
        IntLiteralExpr* value;

       public:
        Tag(Case c) { value = c.number; }
        Tag(Default) { value = nullptr; }

        bool            isDefault() const { return value == nullptr; }
        bool            isCase() const { return value != nullptr; }
        IntLiteralExpr* getCaseNumber() const { return NOT_NULL(value); }
        IntLiteralExpr* testCaseNumber() const { return value; }
    };

    struct BranchEqual {};

   private:
    Tag tag;

   public:
    /// @param tagTokens The `case` or `default` token
    CaseBranch(Token tagToken, Tag tag) : AstNode(tagToken), tag(tag) {}

    Tag getTag() const { return tag; }
};

class SwitchStmt final : public Stmt {
    Expr* exp;

    struct BranchHash {
        std::size_t operator()(CaseBranch*) const;
    };
    struct BranchEqual {
        bool operator()(CaseBranch*, CaseBranch*) const;
    };

    ScopeHashSet<CaseBranch*, BranchHash, BranchEqual> branches;

   public:
    SwitchStmt(Token switchToken, Expr* exp) : Stmt(switchToken), exp(exp) {}

    void push_back(CaseBranch* branch);

    using iterator = decltype(branches)::iterator;
    iterator    begin() { return branches.begin(); }
    iterator    end() { return branches.end(); }
    std::size_t size() const { return branches.size(); }
    bool        empty() const { return branches.empty(); }

    Expr* getExpr() const { return exp; }
};

class JumpScopeStmt : public Stmt {
    Stmt*
        targetScope;  // nullable, null when 'continue'/'break' used out of loop

   public:
    JumpScopeStmt(Token keyword) : Stmt(keyword) {}
    Stmt* getTargetScope() const { return targetScope; }
    void  setTargetScope(Stmt* targetScope) { this->targetScope = targetScope; }
};

class BreakStmt final : public JumpScopeStmt {
   public:
    BreakStmt(Token breakToken) : JumpScopeStmt(breakToken) {}
};

class ContinueStmt final : public JumpScopeStmt {
   public:
    ContinueStmt(Token continueToken) : JumpScopeStmt(continueToken) {}
};

class ReturnStmt final : public Stmt {
    Expr* retExpr;  // nullable

   public:
    ReturnStmt(Token returnToken, Expr* retExpr = nullptr)
        : Stmt(returnToken), retExpr(retExpr) {}

    Expr* getReturnExpr() const { return retExpr; }
};

class PrintfStmt final : public Stmt {
   public:
    enum Identifier : std::int8_t {
        D = 'd',
        S = 's',
        C = 'c',
    };
    using value_type = std::pair<Identifier, Expr*>;

   private:
    std::vector<value_type> params;

   public:
    using iterator       = decltype(params)::iterator;
    using const_iterator = decltype(params)::const_iterator;

    PrintfStmt(Token printfToken, std::vector<value_type> params = {})
        : Stmt(printfToken), params(std::move(params)) {}
    // clang-format off
    iterator       begin()        { return params.begin(); }
    const_iterator begin()  const { return params.begin(); }
    const_iterator cbegin() const { return params.cbegin(); }
    iterator       end()          { return params.end(); }
    const_iterator end()    const { return params.end(); }
    const_iterator cend()   const { return params.cend(); }
    bool           empty()  const { return params.empty(); }
    std::size_t    size()   const { return params.size(); }
    // clang-format on

    void push_back(value_type paramPair) { params.push_back(paramPair); }
    void push_back(Identifier type, Expr* param) {
        // ASSERT(type == D || type == S || type == C);
        params.push_back(std::make_pair(type, param));
    }

    value_type&       at(std::size_t index) { return params.at(index); }
    const value_type& at(std::size_t index) const { return params.at(index); }
};

class DeclStmt final : public Stmt, public std::vector<Decl*> {
   public:
    DeclStmt(Token firstToken) : Stmt(firstToken) {}
};

class IntLiteralExpr final : public Expr {
    std::int32_t value;

   public:
    IntLiteralExpr(Token intcon, Type* intType)
        : Expr(intcon, intType), value(intcon.evaluateIntLiteral()) {}

    Token        getValueToken() const { return getKeywordToken(); }
    std::int32_t getValue() const { return value; }
};

class StringLiteralExpr final : public Expr {
    std::string value;

   public:
    StringLiteralExpr(Token strcon)
        : StringLiteralExpr(strcon, strcon.evaluateStrLiteral()) {}
    StringLiteralExpr(Token keyword, std::string value);

    Token              getValueToken() const { return getKeywordToken(); }
    const std::string& getValue() const { return value; }
    ArrayType*         getType() const {
        return dynamic_cast<ArrayType*>(Expr::getType());
    }
    std::size_t getSize() const { return getType()->getSize(); }
};

class DeclRefExpr final : public Expr {
    Decl* decl = nullptr;  // nullable, null means undefined

   public:
    DeclRefExpr(Token identifier, Decl* decl = nullptr);

    Token            getIdentifier() const { return getKeywordToken(); }
    std::string_view getName() const { return getIdentifier().content; }

    Decl* getDecl() const { return decl; }
    void  LinkDecl(Decl* decl);
    bool  isLinkedDecl() const { return decl != nullptr; }
};

class CastExpr final : public Expr {
   public:
    enum CastKind {
        LValueToRValue,          ///< 左值转右值
        ArrayToPointerDecay,     ///< 数组退化为指针
        FunctionToPointerDecay,  ///< 函数退化为指针
        IntegralCast,            ///< 整型转换
    };

   private:
    Expr*    expr;
    CastKind kind;

   public:
    CastExpr(Expr* expr, QualType targetType, CastKind kind)
        : Expr(expr->getKeywordToken(), targetType), expr(expr), kind(kind) {}

    Expr*    getBaseExpr() const { return expr; }
    CastKind getKind() const { return kind; }

    QualType getSourceType() const { return expr->getQualType(); }
    QualType getDestType() const { return getQualType(); }
};

class FuncCallExpr final : public Expr {
   private:
    Expr* func;

    std::vector<Expr*> paramsLs;

   public:
    /// @param func Must be PointerType of a FunctionType, or an error will be
    /// reported
    FuncCallExpr(Expr* func);

    Expr* getFuncExpr() const { return func; }

    using param_iterator       = decltype(paramsLs)::iterator;
    using const_param_iterator = decltype(paramsLs)::const_iterator;
    using params_range         = iterator_range<param_iterator>;
    using const_params_range   = iterator_range<const_param_iterator>;

    // clang-format off
    param_iterator       param_begin()       { return paramsLs.begin(); }
    const_param_iterator param_begin() const { return paramsLs.end(); }
    param_iterator       param_end()         { return paramsLs.end(); }
    const_param_iterator param_end()   const { return paramsLs.end(); }
    params_range         params()            { return {param_begin(), param_end()}; }
    const_params_range   params()      const { return {param_begin(), param_end()}; }
    bool                 param_empty() const { return paramsLs.empty(); }
    // clang-format on

    void params_push_back(Expr* exp) { paramsLs.push_back(NOT_NULL(exp)); }
    /// Raise error when param mismatch
    void EndParams();
};

class ArrayAccessExpr final : public Expr {
   private:
    Expr* base;
    Expr* index;

   public:
    /// @param base Must be PointerType, or an error will be reported.
    /// @param index Must be IntType, or an error will be reported.
    ArrayAccessExpr(Token lbrack, Expr* base, Expr* index);

    Expr* getBaseExpr() const { return base; }
    Expr* getIndexExpr() const { return index; }
};

class BinaryOpExpr final : public Expr {
   public:
#define CONVERT(type) type = static_cast<int>(Token::Type::type)
    enum class Op {
        CONVERT(PLUS),    // '+'
        CONVERT(MINU),    // '-'
        CONVERT(MULT),    // '*'
        CONVERT(DIV),     // '/'
        CONVERT(MOD),     // '%'
        CONVERT(LSS),     // '<'
        CONVERT(LEQ),     // '<='
        CONVERT(GRE),     // '>'
        CONVERT(GEQ),     // '>='
        CONVERT(EQL),     // '=='
        CONVERT(NEQ),     // '!='
        CONVERT(AND),     // '&&'
        CONVERT(OR),      // '||'
        CONVERT(ASSIGN),  // '='
    };

   private:
    Expr* lhs;
    Expr* rhs;

   public:
    /// @param lhs Must be IntType or CharType, or an error will be reported.
    /// @param rhs Must be IntType or CharType, or an error will be reported.
    BinaryOpExpr(Token opToken, Expr* lhs, Expr* rhs);

    Expr* getLhsExpr() const { return lhs; }
    Expr* getRhsExpr() const { return rhs; }

    Token getOperatorToken() const { return getKeywordToken(); }
    Op    getOperator() const {
        return static_cast<Op>(getOperatorToken().getInferType());
    }
};

class UnaryOpExpr final : public Expr {
   public:
    enum class Op {
        CONVERT(PLUS),  // '+'
        CONVERT(MINU),  // '-'
        CONVERT(NOT),   // '!'
    };
#undef CONVERT

   private:
    Expr* expr;

   public:
    /// @param expr Must be IntType, or an error will be reported.
    UnaryOpExpr(Token opToken, Expr* expr);

    Expr* getExpr() const { return expr; }

    Token getOperatorToken() const { return getKeywordToken(); }
    Op    getOperator() const {
        return static_cast<Op>(getOperatorToken().getInferType());
    }
};
}  // namespace sysy
