#include <algorithm>
#include <exception>
#include <fstream>
#include <ios>
#include <iostream>
#include <list>
#include <memory>
#include <optional>
#include <ostream>
#include <sstream>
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
#include "util/StackTrace.hpp"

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
        output << error.token.line << ' ' << error.type << std::endl;
#else
        output << error.token.line << ':' << error.token.col << ' '
               << error.token.type << ' ' << error.token.content << ' '
               << error.type << ' ' << error.msg << std::endl;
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

[[maybe_unused]] void print_symbol_record(sysy::CompUnit* compUnit) {
    using namespace sysy;

    struct SymbolPrinter {
        struct SymbolItem {
            Token       token;
            std::string type;

            SymbolItem(Token token, std::string type)
                : token(token), type(std::move(type)) {}
        };

        using SymbolTable = std::vector<SymbolItem>;

        std::list<SymbolTable> symbolTables;

        void operator()(CompUnit* cu, std::ostream& os) {
            visitCompUnit(cu);
            size_t index = 1;
            for (SymbolTable& table : symbolTables) {
                for (SymbolItem& item : table) {
                    os << index << ' ' << item.token.content << ' ' << item.type
                       << '\n';
                }

                index++;
            }
        };

       private:
        void visitCompUnit(CompUnit* cu) {
            SymbolTable& table = symbolTables.emplace_back();
            for (Decl* decl : *cu) visitDecl(decl, table);
        }

        void visitDecl(Decl* decl, SymbolTable& table) {
            if (auto* vd = dynamic_cast<VarDecl*>(decl)) {
                visitVarDecl(vd, table);
            } else if (auto* fd = dynamic_cast<FuncDecl*>(decl)) {
                visitFuncDecl(fd, table);
            }
        }

        void visitVarDecl(VarDecl* vd, SymbolTable& table) {
            Token token = vd->getIdentifier();

            std::stringstream ss;

            if (vd->isConst()) {
                ss << "Const";
            } else if (vd->isStatic()) {
                ss << "Static";
            }
            printType(vd->getQualType().getType(), ss);

            table.emplace_back(token, ss.str());
        }

        void visitFuncDecl(FuncDecl* fd, SymbolTable& table) {
            Block* block = fd->getBlock();
            // Ignore builtin functions
            if (block == nullptr) return;

            Token token = fd->getIdentifier();
            if (token.content != "main") {
                std::stringstream ss;
                printType(fd->getType(), ss);
                table.emplace_back(token, ss.str());
            }

            SymbolTable& innerTable = symbolTables.emplace_back();

            for (VarDecl* param : fd->params()) {
                visitVarDecl(param, innerTable);
            }
            visitBlock(block, innerTable);
        }

        void visitBlock(Block* block, SymbolTable& table) {
            for (Stmt* stmt : *block) visitStmt(stmt, table);
        }

        void visitStmt(Stmt* stmt, SymbolTable& table) {
            if (auto* declStmt = dynamic_cast<DeclStmt*>(stmt)) {
                for (Decl* decl : *declStmt) visitDecl(decl, table);
            } else if (auto* blockStmt = dynamic_cast<BlockStmt*>(stmt)) {
                SymbolTable& innerTable = symbolTables.emplace_back();
                visitBlock(blockStmt->getBlock(), innerTable);
            } else if (auto* whileStmt = dynamic_cast<WhileStmt*>(stmt)) {
                if (Stmt* stmt = whileStmt->getStmt()) {
                    visitStmt(stmt, table);
                }
            } else if (auto* ifStmt = dynamic_cast<IfStmt*>(stmt)) {
                if (Stmt* stmt = ifStmt->getThenStmt()) {
                    visitStmt(stmt, table);
                }
                if (Stmt* stmt = ifStmt->getElseStmt()) {
                    visitStmt(stmt, table);
                }
            }
        }

        void printType(Type* type, std::ostream& os) {
            if (type->isIntType()) {
                os << "Int";
            } else if (type->isCharType()) {
                os << "Char";
            } else if (type->isVoidType()) {
                os << "Void";
            } else if (auto* aty = dynamic_cast<ArrayType*>(type)) {
                printType(aty->getBaseType().getType(), os);
                os << "Array";
            } else if (auto* ptr = dynamic_cast<PointerType*>(type)) {
                printType(ptr->getPointeeType().getType(), os);
                os << "Array";
            } else if (auto* fty = dynamic_cast<FunctionType*>(type)) {
                printType(fty->getReturnType().getType(), os);
                os << "Func";
            } else {
                UNREACHABLE();
            }
        }
    };

    std::ofstream output{"./symbol.txt", std::ios_base::out};
    SymbolPrinter symbolPrinter;
    symbolPrinter(compUnit, output);
}

void runPipeline(std::string src) {
    sysy::Lexer lexer{src};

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
}

int main() {
    StackTraceHandler stackTrace;
    try {
        std::optional<std::string> src = read_file();
        if (!src.has_value()) {
            std::cerr << "Cannot open file!" << std::endl;
            return 1;
        }

        runPipeline(std::move(*src));
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Exception: " << e.what() << std::endl;
        stackTrace.PrintExceptionStackTrace();
        return 1;
    } catch (...) {
        std::cerr << "Unknown exception" << std::endl;
        stackTrace.PrintExceptionStackTrace();
        return 1;
    }
}
