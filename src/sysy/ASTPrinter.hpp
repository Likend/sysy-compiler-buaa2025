#pragma once

#include <ostream>

namespace sysy {
class CompUnit;

class ASTPrinter {
    std::ostream& os;

   public:
    ASTPrinter(std::ostream& os) : os(os) {}

    void operator()(CompUnit*);
};
}  // namespace sysy
