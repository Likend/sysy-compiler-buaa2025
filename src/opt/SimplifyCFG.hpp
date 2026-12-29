#pragma once

#include "ir/Pass.hpp"

namespace opt {
class SimplifyCFGPass final : public ir::FunctionPass {
   public:
    bool runOnFunction(ir::Function&) override;
};
}  // namespace opt
