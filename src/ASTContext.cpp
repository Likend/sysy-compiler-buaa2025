#include "ASTContext.hpp"

#include "ASTNode.hpp"

sysy::ASTContext::~ASTContext() {
    for (AstNode* nodePtr : allocatedNodes) {
        nodePtr->~AstNode();
    }
}
