#include "ASTPrinter.hpp"

#include <ostream>

#include "sysy/ASTNode.hpp"
#include "sysy/Type.hpp"
#include "util/assert.hpp"

using namespace sysy;

namespace {
class ASTPrinterWorker {
    std::ostream& os;
    std::size_t   level = 0;

   public:
    ASTPrinterWorker(const ASTPrinterWorker&)            = default;
    ASTPrinterWorker(ASTPrinterWorker&&)                 = default;
    ASTPrinterWorker& operator=(const ASTPrinterWorker&) = delete;
    ASTPrinterWorker& operator=(ASTPrinterWorker&&)      = delete;
    ASTPrinterWorker(std::ostream& os) : os(os) {}

    void printCompUnit(CompUnit*);

    void printBlock(Block*);

    void printDecl(Decl*);
    void printVarDecl(VarDecl*);
    void printFuncDecl(FuncDecl*);

    void printStmt(Stmt*);
    void printExprStmt(ExprStmt*);
    void printBlockStmt(BlockStmt*);
    void printIfStmt(IfStmt*);
    void printWhileStmt(WhileStmt*);
    void printSwitchStmt(SwitchStmt*);
    void printBreakStmt(BreakStmt*);
    void printContinueStmt(ContinueStmt*);
    void printReturnStmt(ReturnStmt*);
    void printPrintfStmt(PrintfStmt*);
    void printDeclStmt(DeclStmt*);

    void printExpr(Expr*);
    void printIntLiteralExpr(IntLiteralExpr*);
    void printStringLiteralExpr(StringLiteralExpr*);
    void printDeclRefExpr(DeclRefExpr*);
    void printCastExpr(CastExpr*);
    void printFuncCallExpr(FuncCallExpr*);
    void printArrayAccessExpr(ArrayAccessExpr*);
    void printBinaryOpExpr(BinaryOpExpr*);
    void printUnaryOpExpr(UnaryOpExpr*);

   private:
    void printIdent();
    void printASTNode(AstNode* node, const char* name, QualType type = {});
    void printEscapeString(std::string_view sv);
};
}  // namespace

void ASTPrinterWorker::printIdent() {
    for (std::size_t i = 0; i < level; i++) os << "  ";
}
void ASTPrinterWorker::printASTNode(AstNode* node, const char* name,
                                    QualType type) {
    printIdent();
    os << name;
    if (!type.isNull()) os << ' ' << type;
    os << " [" << node->getKeywordToken().content << ']';
}

void ASTPrinterWorker::printEscapeString(std::string_view sv) {
    for (char c : sv) {
        // clang-format off
        switch (c) {
            case '\t': os << "\\t"; break;
            case '\n': os << "\\n"; break;
            case '\'': os << "\\'"; break;
            case '"': os << "\\\""; break;
            default: os << c;
        }
        // clang-format on
    }
}

void ASTPrinterWorker::printCompUnit(CompUnit* cu) {
    printASTNode(cu, "CompUnit");
    os << '\n';

    level++;
    for (Decl* decl : *cu) printDecl(decl);
}

void ASTPrinterWorker::printBlock(Block* b) {
    printASTNode(b, "Block");
    os << '\n';

    level++;
    for (Stmt* stmt : *b) printStmt(stmt);
    level--;
}

void ASTPrinterWorker::printDecl(Decl* decl) {
    if (auto* vd = dynamic_cast<VarDecl*>(decl)) {
        printVarDecl(vd);
    } else if (auto* fd = dynamic_cast<FuncDecl*>(decl)) {
        printFuncDecl(fd);
    } else {
        UNREACHABLE();
    }
}
void ASTPrinterWorker::printVarDecl(VarDecl* vd) {
    printASTNode(vd, "VarDecl", vd->getQualType());
    if (vd->isStatic()) os << " static";
    if (vd->isInvalid()) os << " invalid";
    os << '\n';

    level++;
    for (Expr* init : vd->inits()) {
        printExpr(init);
    }
    level--;
}
void ASTPrinterWorker::printFuncDecl(FuncDecl* fd) {
    printASTNode(fd, "FuncDecl", fd->getQualType());
    os << '\n';

    level++;
    for (VarDecl* param : fd->params()) {
        printVarDecl(param);
    }
    if (fd->getBlock()) printBlock(fd->getBlock());
    level--;
}

void ASTPrinterWorker::printStmt(Stmt* s) {
    if (auto* es = dynamic_cast<ExprStmt*>(s)) {
        printExprStmt(es);
    } else if (auto* bs = dynamic_cast<BlockStmt*>(s)) {
        printBlockStmt(bs);
    } else if (auto* is = dynamic_cast<IfStmt*>(s)) {
        printIfStmt(is);
    } else if (auto* ws = dynamic_cast<WhileStmt*>(s)) {
        printWhileStmt(ws);
    } else if (auto* ss = dynamic_cast<SwitchStmt*>(s)) {
        printSwitchStmt(ss);
    } else if (auto* bs = dynamic_cast<BreakStmt*>(s)) {
        printBreakStmt(bs);
    } else if (auto* cs = dynamic_cast<ContinueStmt*>(s)) {
        printContinueStmt(cs);
    } else if (auto* rs = dynamic_cast<ReturnStmt*>(s)) {
        printReturnStmt(rs);
    } else if (auto* ds = dynamic_cast<DeclStmt*>(s)) {
        printDeclStmt(ds);
    } else if (auto* ps = dynamic_cast<PrintfStmt*>(s)) {
        printPrintfStmt(ps);
    } else {
        UNREACHABLE();
    }
}
void ASTPrinterWorker::printExprStmt(ExprStmt* es) {
    printASTNode(es, "ExprStmt");
    os << '\n';

    level++;
    for (Expr* e : *es) {
        printExpr(e);
    }
    level--;
}
void ASTPrinterWorker::printBlockStmt(BlockStmt* bs) {
    printASTNode(bs, "BlockStmt");
    os << '\n';

    level++;
    printBlock(bs->getBlock());
    level--;
}
void ASTPrinterWorker::printIfStmt(IfStmt* is) {
    printASTNode(is, "IfStmt");
    if (is->getThenStmt()) os << " then";
    if (is->getElseStmt()) os << " else";
    os << '\n';

    level++;
    printExpr(is->getCond());
    if (is->getThenStmt()) printStmt(is->getThenStmt());
    if (is->getElseStmt()) printStmt(is->getElseStmt());
    level--;
};
void ASTPrinterWorker::printWhileStmt(WhileStmt* ws) {
    printASTNode(ws, "WhileStmt");
    os << '\n';

    level++;
    printExpr(ws->getCond());
    if (ws->getStmt()) printStmt(ws->getStmt());
    level--;
}
void ASTPrinterWorker::printSwitchStmt(SwitchStmt* ss) {
    printASTNode(ss, "SwitchStmt");
    os << '\n';

    level++;
    for (CaseBranch* branch : *ss) {
        printIdent();
        os << "branck ";
        if (branch->getTag().isDefault()) {
            os << "default\n";
        } else {
            os << "case\n";
            level++;
            printIntLiteralExpr(branch->getTag().getCaseNumber());
            level--;
        }
        level++;
        for (Stmt* stmt : *branch) {
            printStmt(stmt);
        }
        level--;
    }
    level--;
}
void ASTPrinterWorker::printBreakStmt(BreakStmt* bs) {
    printASTNode(bs, "BreakStmt");
    os << '\n';
}
void ASTPrinterWorker::printContinueStmt(ContinueStmt* cs) {
    printASTNode(cs, "ContinueStmt");
    os << '\n';
}
void ASTPrinterWorker::printReturnStmt(ReturnStmt* rs) {
    printASTNode(rs, "ReturnStmt");
    os << '\n';
    level++;
    if (Expr* expr = rs->getReturnExpr()) {
        printExpr(expr);
    } else {
        os << " <null>\n";
    }
    level--;
}
void ASTPrinterWorker::printPrintfStmt(PrintfStmt* ps) {
    printASTNode(ps, "PrintfStmt");
    os << '\n';
    level++;
    for (auto [id, expr] : *ps) {
        printIdent();
        os << "Op " << static_cast<char>(id) << '\n';
        printExpr(expr);
    }
    level--;
}
void ASTPrinterWorker::printDeclStmt(DeclStmt* ds) {
    printASTNode(ds, "DeclStmt");
    os << '\n';
    level++;
    for (Decl* d : *ds) printDecl(d);
    level--;
}

void ASTPrinterWorker::printExpr(Expr* expr) {
    if (auto* ile = dynamic_cast<IntLiteralExpr*>(expr)) {
        printIntLiteralExpr(ile);
    } else if (auto* sle = dynamic_cast<StringLiteralExpr*>(expr)) {
        printStringLiteralExpr(sle);
    } else if (auto* dre = dynamic_cast<DeclRefExpr*>(expr)) {
        printDeclRefExpr(dre);
    } else if (auto* ce = dynamic_cast<CastExpr*>(expr)) {
        printCastExpr(ce);
    } else if (auto* fce = dynamic_cast<FuncCallExpr*>(expr)) {
        printFuncCallExpr(fce);
    } else if (auto* aae = dynamic_cast<ArrayAccessExpr*>(expr)) {
        printArrayAccessExpr(aae);
    } else if (auto* boe = dynamic_cast<BinaryOpExpr*>(expr)) {
        printBinaryOpExpr(boe);
    } else if (auto* uoe = dynamic_cast<UnaryOpExpr*>(expr)) {
        printUnaryOpExpr(uoe);
    } else {
        UNREACHABLE();
    }
}
void ASTPrinterWorker::printIntLiteralExpr(IntLiteralExpr* ile) {
    printASTNode(ile, "IntLiteralExpr", ile->getQualType());
    os << ' ' << ile->getValue() << '\n';
}
void ASTPrinterWorker::printStringLiteralExpr(StringLiteralExpr* sle) {
    printASTNode(sle, "StringLiteralExpr", sle->getQualType());
    os << " \"";
    printEscapeString(sle->getValue());
    os << "\"\n";
}
void ASTPrinterWorker::printDeclRefExpr(DeclRefExpr* dre) {
    printASTNode(dre, "DeclRefExpr", dre->getQualType());
    os << " ref ";
    if (Decl* decl = dre->getDecl()) {
        os << decl->getName();
    } else {
        os << "<undefined>";
    }
    os << '\n';
}
void ASTPrinterWorker::printCastExpr(CastExpr* ce) {
    printASTNode(ce, "CastExpr", ce->getQualType());
    os << " kind ";
    auto kindName = [ce]() {
        switch (ce->getKind()) {
            case CastExpr::LValueToRValue:
                return "LValueToRValue";
            case CastExpr::ArrayToPointerDecay:
                return "ArrayToPointerDecay";
            case CastExpr::FunctionToPointerDecay:
                return "FunctionToPointerDecay";
            case CastExpr::IntegralCast:
                return "IntegralCast";
        }
        UNREACHABLE();
    };
    os << kindName() << '\n';

    level++;
    printExpr(ce->getBaseExpr());
    level--;
}
void ASTPrinterWorker::printFuncCallExpr(FuncCallExpr* fce) {
    printASTNode(fce, "FuncCallExpr", fce->getQualType());
    os << '\n';

    level++;
    printExpr(fce->getFuncExpr());
    for (Expr* param : fce->params()) {
        printExpr(param);
    }
    level--;
}
void ASTPrinterWorker::printArrayAccessExpr(ArrayAccessExpr* aae) {
    printASTNode(aae, "ArrayAccessExpr", aae->getQualType());
    os << '\n';

    level++;
    printExpr(aae->getBaseExpr());
    printExpr(aae->getIndexExpr());
    level--;
}
void ASTPrinterWorker::printBinaryOpExpr(BinaryOpExpr* boe) {
    printASTNode(boe, "BinaryOpExpr", boe->getQualType());
    os << ' ' << boe->getOperatorToken().getInferType();
    os << '\n';

    level++;
    printExpr(boe->getLhsExpr());
    printExpr(boe->getRhsExpr());
    level--;
}
void ASTPrinterWorker::printUnaryOpExpr(UnaryOpExpr* uoe) {
    printASTNode(uoe, "UnaryOpExpr", uoe->getQualType());
    os << ' ' << uoe->getOperatorToken().getInferType();
    os << '\n';

    level++;
    printExpr(uoe->getExpr());
    level--;
}

void sysy::ASTPrinter::operator()(CompUnit* cu) {
    ASTPrinterWorker{os}.printCompUnit(cu);
}
