#pragma once

#include "ir/Pass.hpp"

namespace opt {
class RemoveUnusePass final : public ir::FunctionPass {
   public:
    bool runOnFunction(ir::Function&) override;

   private:
    bool RemoveUnreachableBranch(ir::Function& f);
};
}  // namespace opt
