#pragma once

#include <ostream>

#include "ASTNode.hpp"

namespace sysy {
class ASTPrinter {
    std::ostream& os;

   public:
    ASTPrinter(std::ostream& os) : os(os) {}

    void operator()(CompUnit*);
};
}  // namespace sysy
