#include <algorithm>
#include <fstream>
#include <ios>
#include <iostream>
#include <memory>
#include <optional>
#include <string>

#include "ASTContext.hpp"
#include "ASTNode.hpp"
#include "CSTVisitor.hpp"
#include "ir/LLVMContext.hpp"
#include "IRGenerator.hpp"
#include "Type.hpp"

#ifndef DEBUG_TOKEN_TYPE_NAME
#define DEBUG_TOKEN_TYPE_NAME
#endif
#include "Error.hpp"
#include "Grammer.hpp"
#include "Lexer.hpp"
#include "Token.hpp"

std::optional<std::string> read_file() {
    std::ifstream file{"./testfile.txt"};
    if (file)
        return std::string{std::istreambuf_iterator<char>(file),
                           std::istreambuf_iterator<char>()};
    else
        return std::nullopt;
}

void print_error_infos() {
    if (sysy::error_infos.size() == 0) return;
    std::cout << "Error count: " << sysy::error_infos.size() << std::endl;
    std::stable_sort(sysy::error_infos.begin(), sysy::error_infos.end(),
                     [](const sysy::ErrorInfo& a, const sysy::ErrorInfo& b) {
                         if (a.token.line != b.token.line)
                             return a.token.line < b.token.line;
                         return a.token.col < b.token.col;
                     });
    std::ofstream output{"./error.txt", std::ios_base::out};
    for (auto& error : sysy::error_infos) {
#ifdef NDEBUG
        output << error.token.line << ' ' << static_cast<char>(error.type)
               << std::endl;
#else
        output << error.token.line << ':' << error.token.col << ' '
               << error.token.type << ' ' << error.token.content << ' '
               << static_cast<char>(error.type) << ' ' << error.msg
               << std::endl;
#endif
    }
}

void print_lexer(sysy::Lexer& lexer) {
    std::ofstream output{"./lexer.txt", std::ios_base::out};
    for (const sysy::Token& token : lexer) {
        output << token.type << ' ' << token.content << '\n';
    }
}

void print_ast(const sysy::CSTNode& ast) {
    std::ofstream output{"./parser.txt", std::ios_base::out};
    output << ast;
}

void print_symbol_record(sysy::CompUnit* compUnit) {
    using namespace sysy;

    struct SymbolPrinter {
        std::ostream& os;

        SymbolPrinter(std::ostream& os) : os(os) {}

        void operator()(CompUnit* cu, unsigned scopeId = 1) {
            for (Decl* decl : *cu) (*this)(decl, scopeId);
        };

        void operator()(Decl* decl, unsigned scopeId) {
            if (auto* vd = dynamic_cast<VarDecl*>(decl)) {
                (*this)(vd, scopeId);
            } else if (auto* fd = dynamic_cast<FuncDecl*>(decl)) {
                (*this)(fd, scopeId);
            }
        }

        void operator()(VarDecl* vd, unsigned scopeId) {
            Token token = vd->getIdentifier();
            os << scopeId << ' ' << token.content << ' ';

            if (vd->isConst()) {
                os << "Const";
            } else if (vd->isStatic()) {
                os << "Static";
            }
            printType(vd->getType());
            os << '\n';
        }

        void operator()(FuncDecl* fd, unsigned scopeId) {
            Block* block = fd->getBlock();
            // Ignore builtin functions
            if (block == nullptr) return;

            Token token = fd->getIdentifier();
            if (token.content != "main") {
                os << scopeId << ' ' << token.content << ' ';
                printType(fd->getType());
                os << '\n';
            }

            printBlock(block);
        }

       private:
        unsigned scopeCount = 1;

        void printBlock(Block* block) {
            unsigned scopeId = ++scopeCount;
            for (Stmt* stmt : *block) printStmt(stmt, scopeId);
        }

        void printStmt(Stmt* stmt, unsigned scopeId) {
            if (auto* declStmt = dynamic_cast<DeclStmt*>(stmt)) {
                for (Decl* decl : *declStmt) (*this)(decl, scopeId);
            } else if (auto* blockStmt = dynamic_cast<BlockStmt*>(stmt)) {
                printBlock(blockStmt->getBlock());
            } else if (auto* whileStmt = dynamic_cast<WhileStmt*>(stmt)) {
                if (Stmt* stmt = whileStmt->getStmt()) {
                    printStmt(stmt, scopeId);
                }
            }
        }

        void printType(Type* type) {
            if (type->isIntType()) {
                os << "Int";
            } else if (type->isCharType()) {
                os << "Char";
            } else if (type->isVoidType()) {
                os << "Void";
            } else if (auto* aty = dynamic_cast<ArrayType*>(type)) {
                printType(aty->getBaseType());
                os << "Array";
            } else if (auto* fty = dynamic_cast<FunctionType*>(type)) {
                printType(fty->getReturnType());
                os << "Func";
            }
        }
    };

    std::ofstream output{"./symbol.txt", std::ios_base::out};
    SymbolPrinter symbolPrinter{output};
    symbolPrinter(compUnit);
}

int main() {
    std::optional<std::string> src = read_file();
    if (!src.has_value()) {
        std::cerr << "Cannot open file!" << std::endl;
        return 1;
    }

    sysy::Lexer lexer{*src};

    auto it  = lexer.begin();
    auto ast = parse_grammer(it);
    print_ast(*ast);

    sysy::ASTContext  astCtx;
    sysy::CSTVisitor  cstVisitor{astCtx};
    ir::LLVMContext   llvmContext;
    sysy::IRGenerator irGenerator{llvmContext};

    sysy::CompUnit* compUnit = cstVisitor(*ast);
    print_symbol_record(compUnit);
    print_error_infos();

    if (*it) {
        std::cerr << "Unexpected Token: " << (*it).type << " in " << (*it).line
                  << ':' << (*it).col << std::endl;
    }

    return 0;
}
