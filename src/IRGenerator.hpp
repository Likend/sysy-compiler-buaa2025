#pragma once

#include <memory>

namespace ir {
class LLVMContext;
class Module;
}  // namespace ir

namespace sysy {
class CompUnit;

class IRGenerator {
   public:
    IRGenerator(ir::LLVMContext& context) : context(context) {}

    std::unique_ptr<ir::Module> operator()(CompUnit*);

   private:
    ir::LLVMContext& context;
};
}  // namespace sysy
