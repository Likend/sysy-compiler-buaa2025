#include "ASTContext.hpp"

#include "sysy/ASTNode.hpp"

sysy::ASTContext::~ASTContext() {
    for (AstNode* nodePtr : allocatedNodes) {
        nodePtr->~AstNode();
    }
}
