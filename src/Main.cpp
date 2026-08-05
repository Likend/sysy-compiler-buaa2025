#include <algorithm>
#include <fstream>
#include <ios>
#include <iostream>
#include <memory>
#include <optional>
#include <string>

#include "ASTContext.hpp"
#include "ASTNode.hpp"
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
#include "CSTVisitor.hpp"
#include "ir/IRPrinter.hpp"
#include "ir/LLVMContext.hpp"
#include "ir/Pass.hpp"
#include "ir/WellForm.hpp"
#include "IRGenerator.hpp"
#include "opt/ConstantPropagation.hpp"
#include "opt/FunctionInline.hpp"
#include "opt/MemToReg.hpp"
#include "opt/RemoveUnuse.hpp"
#include "opt/SimplifyCFG.hpp"
#include "opt/SubexprElimination.hpp"
#include "opt/TailDuplicate.hpp"

#ifndef DEBUG_TOKEN_TYPE_NAME
#define DEBUG_TOKEN_TYPE_NAME
#endif
#include "Error.hpp"
#include "Grammer.hpp"
#include "Lexer.hpp"
#include "SymbolTable.hpp"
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

// void print_symbol_record(std::vector<sysy::SymbolRecord> records) {
//     std::ofstream output{"./symbol.txt", std::ios_base::out};
//     std::stable_sort(records.begin(), records.end(),
//                      [](const SymbolRecord& a, const SymbolRecord& b) {
//                          return a.scope_index < b.scope_index;
//                      });
//     for (const sysy::SymbolRecord& record : records) {
//         output << record.scope_index << ' ' << record.ident_name << ' '
//                << record.attr.type << std::endl;
//     }
// }

int main() {
    using namespace codegen;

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

    sysy::CompUnit*             compUnit = cstVisitor(*ast);
    std::unique_ptr<ir::Module> module   = irGenerator(compUnit);

    // print_symbol_record(visitor.records);

    if (sysy::error_infos.empty()) {
        std::ofstream ir_file{"llvm_ir.txt", std::ios_base::out};
        std::ofstream mir_file{"mir.txt", std::ios_base::out};
        std::ofstream mips_file{"mips.txt", std::ios_base::out};

        ir::PassManager pm{
            new ir::WellFormPass{},
            new opt::MemToRegPass{},
            new ir::IRPrinterPass{ir_file},
            new opt::ConstantPropagationPass{},
            new opt::SimplifyCFGPass{},
            new opt::RemoveUnusePass{},
            new opt::FunctionInlinePass{},
            new opt::SimplifyCFGPass{},
            new opt::TailDuplicatePass{},
            new opt::MemToRegPass{},
            new opt::SubexprEliminationPass{},
            new opt::ConstantPropagationPass{},
            new opt::RemoveUnusePass{},

            new codegen::MachineModuleAnalysisPass{},
            new codegen::IRTranslator{},
            new codegen::MIRPrinterPass{mir_file},
            new codegen::ConstantPropagationPass{},
            new codegen::MovePropagationPass{},
            new codegen::RewriteLoadStorePass{},
            new codegen::RewriteBranchPass{},
            new codegen::RemoveUnusePass{},

            // not ssa from bellow
            new codegen::LinerScanRegisterAllocPass{
                REG_T0, REG_T1, REG_T2, REG_T3, REG_T4, REG_T5, REG_T6, REG_T7,
                REG_S0, REG_S1, REG_S2, REG_S3, REG_S4, REG_S5, REG_S6, REG_S7,
                REG_V1, REG_K0, REG_K1},
            new codegen::ReplaceRegisterPass{REG_T8, REG_T9},
            new codegen::FillFramePass{},
            new codegen::RemoveJumpPass{},
            new codegen::MipsPrinterPass{mips_file},
        };
        pm.run(*module);
    }
    print_error_infos();

    if (*it) {
        std::cerr << "Unexpected Token: " << (*it).type << " in " << (*it).line
                  << ':' << (*it).col << std::endl;
    }

    return 0;
}
