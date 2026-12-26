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

#ifndef DEBUG_TOKEN_TYPE_NAME
#define DEBUG_TOKEN_TYPE_NAME
#endif

#include "codegen/MachineModule.hpp"
#include "codegen/pass/ConstantPropagation.hpp"
#include "codegen/pass/FillFrame.hpp"
#include "codegen/pass/IRTranslator.hpp"
#include "codegen/pass/LinerScanRegisterAlloc.hpp"
#include "codegen/pass/MipsPrinter.hpp"
#include "codegen/pass/MIRPrinter.hpp"
#include "codegen/pass/MovePropagation.hpp"
#include "codegen/pass/RemoveJump.hpp"
#include "codegen/pass/RemoveUnuse.hpp"
#include "codegen/pass/ReplaceRegister.hpp"
#include "codegen/pass/RewriteBranch.hpp"
#include "codegen/pass/RewriteLoadStore.hpp"
#include "codegen/Register.hpp"
#include "ir/IRPrinter.hpp"
#include "ir/LLVMContext.hpp"
#include "ir/Pass.hpp"
#include "ir/WellForm.hpp"
#include "opt/ConstantPropagation.hpp"
#include "opt/FunctionInline.hpp"
#include "opt/MemToReg.hpp"
#include "opt/RemoveUnuse.hpp"
#include "opt/SimplifyCFG.hpp"
#include "opt/SubexprElimination.hpp"
#include "opt/TailDuplicate.hpp"
#include "sysy/ASTContext.hpp"
#include "sysy/ASTNode.hpp"
#include "sysy/ASTPrinter.hpp"
#include "sysy/CSTVisitor.hpp"
#include "sysy/Error.hpp"
#include "sysy/Grammer.hpp"
#include "sysy/IRGenerator.hpp"
#include "sysy/Lexer.hpp"
#include "sysy/Token.hpp"
#include "sysy/Type.hpp"
#include "util/StackTrace.hpp"

std::optional<std::string> read_file() {
    std::ifstream file{"./testfile.txt"};
    if (file)
        return std::string{std::istreambuf_iterator<char>(file),
                           std::istreambuf_iterator<char>()};
    else
        return std::nullopt;
}

bool PrintErrorInfos() {
    if (sysy::error_infos.empty()) return false;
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
               << error.token.getFullType() << ' ' << error.token.content << ' '
               << error.type << ' ' << error.msg << std::endl;
#endif
    }
    return true;
}

void print_lexer(sysy::Lexer& lexer) {
    std::ofstream output{"./lexer.txt", std::ios_base::out};
    for (const sysy::Token& token : lexer) {
        output << token.getFullType() << ' ' << token.content << '\n';
    }
}

void print_ast(const sysy::CSTNode& ast) {
    std::ofstream output{"./parser.txt", std::ios_base::out};
    output << ast;
}

[[maybe_unused]] void PrintSymbolRecord(sysy::CompUnit* compUnit) {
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
            std::size_t index = 1;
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
            } else {
                UNREACHABLE();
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
            } else if (auto* printfStmt = dynamic_cast<SwitchStmt*>(stmt)) {
                for (CaseBranch* branch : *printfStmt) {
                    for (Stmt* stmt : *branch) {
                        visitStmt(stmt, table);
                    }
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

bool runPipeline(std::string src) {
    using namespace codegen;

    sysy::Lexer lexer{src};

    auto it  = lexer.begin();
    auto cst = parse_grammer(it);
    if (!cst || it != lexer.end()) {
        std::cout << "Error at " << it->line << ':' << it->col << std::endl;
        return false;
    }
    print_ast(*cst);

    std::ofstream    astFile{"./ast.txt", std::ios_base::out};
    sysy::ASTPrinter astPrinter{astFile};

    sysy::ASTContext astCtx;
    sysy::CSTVisitor cstVisitor{astCtx};

    sysy::CompUnit* compUnit = cstVisitor(*cst);
    PrintSymbolRecord(compUnit);
    astPrinter(compUnit);

    bool hasError = PrintErrorInfos();
    if (hasError) return true;

    ir::LLVMContext   llvmContext;
    sysy::IRGenerator irGenerator{llvmContext};

    std::unique_ptr<ir::Module> module = irGenerator(compUnit);

    std::ofstream ir_file{"llvm_ir.txt", std::ios_base::out};
    std::ofstream ir1_file{"llvm_ir1.txt", std::ios_base::out};
    std::ofstream ir2_file{"llvm_ir2.txt", std::ios_base::out};
    std::ofstream ir3_file{"llvm_ir3.txt", std::ios_base::out};
    std::ofstream ir4_file{"llvm_ir4.txt", std::ios_base::out};
    std::ofstream ir5_file{"llvm_ir5.txt", std::ios_base::out};
    std::ofstream mir_file{"mir.txt", std::ios_base::out};
    std::ofstream mir1_file{"mir1.txt", std::ios_base::out};
    std::ofstream mir2_file{"mir2.txt", std::ios_base::out};
    std::ofstream mir3_file{"mir3.txt", std::ios_base::out};
    std::ofstream mips_file{"mips.txt", std::ios_base::out};

    ir::PassManager pm{
        new ir::WellFormPass{},
        new opt::MemToRegPass{},
        new ir::IRPrinterPass{ir_file},
        new opt::ConstantPropagationPass{},
        new ir::IRPrinterPass{ir1_file},
        new opt::SimplifyCFGPass{},
        new opt::RemoveUnusePass{},
        new opt::FunctionInlinePass{},
        new opt::SimplifyCFGPass{},
        new ir::IRPrinterPass{ir2_file},
        new opt::TailDuplicatePass{},
        new opt::MemToRegPass{},
        new ir::IRPrinterPass{ir3_file},
        new opt::SubexprEliminationPass{},
        new ir::IRPrinterPass{ir4_file},
        new opt::ConstantPropagationPass{},
        new ir::IRPrinterPass{ir5_file},
        new opt::RemoveUnusePass{},

        new codegen::MachineModuleAnalysisPass{},
        new codegen::IRTranslator{},
        new codegen::MIRPrinterPass{mir_file},
        new codegen::ConstantPropagationPass{},
        new codegen::MovePropagationPass{},
        new codegen::RewriteLoadStorePass{},
        new codegen::MIRPrinterPass{mir1_file},
        new codegen::RewriteBranchPass{},
        new codegen::MIRPrinterPass{mir2_file},
        new codegen::RemoveUnusePass{},

        // not ssa from bellow
        new codegen::LinerScanRegisterAllocPass{
            REG_T0, REG_T1, REG_T2, REG_T3, REG_T4, REG_T5, REG_T6, REG_T7,
            REG_S0, REG_S1, REG_S2, REG_S3, REG_S4, REG_S5, REG_S6, REG_S7,
            REG_V1, REG_K0, REG_K1},
        new codegen::ReplaceRegisterPass{REG_T8, REG_T9},
        new codegen::MIRPrinterPass{mir3_file},
        new codegen::FillFramePass{},
        new codegen::RemoveJumpPass{},
        new codegen::MipsPrinterPass{mips_file},
    };
    pm.run(*module);
    return true;
}

int main() {
    StackTraceHandler stackTrace;
    try {
        std::optional<std::string> src = read_file();
        if (!src.has_value()) {
            std::cerr << "Cannot open file!" << std::endl;
            return 1;
        }

        bool result = runPipeline(std::move(*src));
        return result ? 0 : 1;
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
