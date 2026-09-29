#include "ASTPrinter.hpp"

#include <ostream>

#include "ASTNode.hpp"
#include "Type.hpp"

using namespace sysy;

namespace {
class ASTPrinterWorker {
    std::ostream& os;
    size_t        level = 0;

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
    void printExprStmt(ExpStmt*);
    void printBlockStmt(BlockStmt*);
    void printIfStmt(IfStmt*);
    void printWhileStmt(WhileStmt*);
    void printSwitchStmt(SwitchStmt*);
    void printBreakStmt(BreakStmt*);
    void printContinueStmt(ContinueStmt*);
    void printReturnStmt(ReturnStmt*);
    void printDeclStmt(DeclStmt*);

    void printExpr(Exp*);
    void printIntLiteralExpr(IntLiteralExp*);
    void printStringLiteralExpr(StringLiteralExp*);
    void printDeclRefExpr(DeclRefExp*);
    void printCastExpr(CastExpr*);
    void printFuncCallExpr(FuncCallExp*);
    void printArrayAccessExpr(ArrayAccessExp*);
    void printBinaryOpExpr(BinaryOpExp*);
    void printUnaryOpExpr(UnaryOpExp*);

   private:
    void printASTNode(AstNode* node, const char* name, QualType type = {});
    void printEscapeString(std::string_view sv);
};
}  // namespace

void ASTPrinterWorker::printASTNode(AstNode* node, const char* name,
                                    QualType type) {
    for (size_t i = 0; i < level; i++) os << "  ";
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
    for (Exp* init : vd->inits()) {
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
    if (auto* es = dynamic_cast<ExpStmt*>(s)) {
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
    } else {
        UNREACHABLE();
    }
}
void ASTPrinterWorker::printExprStmt(ExpStmt* es) {
    printASTNode(es, "ExprStmt");
    os << '\n';

    level++;
    for (Exp* e : *es) {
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
    if (Exp* expr = rs->getReturnExp()) {
        printExpr(expr);
    } else {
        os << " <null>\n";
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

void ASTPrinterWorker::printExpr(Exp* expr) {
    if (auto* ile = dynamic_cast<IntLiteralExp*>(expr)) {
        printIntLiteralExpr(ile);
    } else if (auto* sle = dynamic_cast<StringLiteralExp*>(expr)) {
        printStringLiteralExpr(sle);
    } else if (auto* dre = dynamic_cast<DeclRefExp*>(expr)) {
        printDeclRefExpr(dre);
    } else if (auto* ce = dynamic_cast<CastExpr*>(expr)) {
        printCastExpr(ce);
    } else if (auto* fce = dynamic_cast<FuncCallExp*>(expr)) {
        printFuncCallExpr(fce);
    } else if (auto* aae = dynamic_cast<ArrayAccessExp*>(expr)) {
        printArrayAccessExpr(aae);
    } else if (auto* boe = dynamic_cast<BinaryOpExp*>(expr)) {
        printBinaryOpExpr(boe);
    } else if (auto* uoe = dynamic_cast<UnaryOpExp*>(expr)) {
        printUnaryOpExpr(uoe);
    } else {
        UNREACHABLE();
    }
}
void ASTPrinterWorker::printIntLiteralExpr(IntLiteralExp* ile) {
    printASTNode(ile, "IntLiteralExpr", ile->getQualType());
    os << ' ' << ile->getValue() << '\n';
}
void ASTPrinterWorker::printStringLiteralExpr(StringLiteralExp* sle) {
    printASTNode(sle, "StringLiteralExpr", sle->getQualType());
    os << " \"";
    printEscapeString(sle->getValue());
    os << "\"\n";
}
void ASTPrinterWorker::printDeclRefExpr(DeclRefExp* dre) {
    printASTNode(dre, "DeclRefExpr", dre->getQualType());
    os << " ref " << dre->getDecl()->getName() << '\n';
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
    };
    os << kindName() << '\n';

    level++;
    printExpr(ce->getBaseExpr());
    level--;
}
void ASTPrinterWorker::printFuncCallExpr(FuncCallExp* fce) {
    printASTNode(fce, "FuncCallExpr", fce->getQualType());
    os << '\n';

    level++;
    printExpr(fce->getFuncExpr());
    for (Exp* param : fce->params()) {
        printExpr(param);
    }
    level--;
}
void ASTPrinterWorker::printArrayAccessExpr(ArrayAccessExp* aae) {
    printASTNode(aae, "ArrayAccessExpr", aae->getQualType());
    os << '\n';

    level++;
    printExpr(aae->getBaseExp());
    printExpr(aae->getIndexExp());
    level--;
}
void ASTPrinterWorker::printBinaryOpExpr(BinaryOpExp* boe) {
    printASTNode(boe, "BinaryOpExpr", boe->getQualType());
    os << ' ' << boe->getOperatorToken().type;
    os << '\n';

    level++;
    printExpr(boe->getLhsExp());
    printExpr(boe->getRhsExp());
    level--;
}
void ASTPrinterWorker::printUnaryOpExpr(UnaryOpExp* uoe) {
    printASTNode(uoe, "UnaryOpExpr", uoe->getQualType());
    os << ' ' << uoe->getOperatorToken().type;
    os << '\n';

    level++;
    printExpr(uoe->getExp());
    level--;
}

void sysy::ASTPrinter::operator()(CompUnit* cu) {
    ASTPrinterWorker{os}.printCompUnit(cu);
}
