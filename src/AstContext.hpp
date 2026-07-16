#pragma once

#include <memory_resource>
#include <utility>

#include "ast_node.hpp"

class AstContext {
   private:
    std::pmr::monotonic_buffer_resource memoryPool;
    std::vector<AstNode*>               allocatedNodes;

   public:
    ~AstContext() {
        for (AstNode* nodePtr : allocatedNodes) {
            nodePtr->~AstNode();
        }
    }

    template <typename T, typename... Args>
    T* Make(Args&&... args) {
        void* ptr  = memoryPool.allocate(sizeof(T), alignof(T));
        T*    node = new (ptr) T(std::forward<Args>(args)...);
        allocatedNodes.push_back(node);
        return node;
    }
};
