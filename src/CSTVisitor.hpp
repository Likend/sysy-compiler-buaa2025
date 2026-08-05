#pragma once

namespace sysy {
struct CSTNode;
class ASTContext;
class CompUnit;

class CSTVisitor {
   public:
    CSTVisitor(ASTContext& astContext) : ctx(astContext) {};

    CompUnit* operator()(const CSTNode& node);

   private:
    ASTContext& ctx;
};
}  // namespace sysy
