#pragma once

#include <memory_resource>
#include <type_traits>
#include <utility>
#include <vector>

namespace sysy {
class AstNode;

class ASTContext {
   private:
    std::pmr::monotonic_buffer_resource memoryPool;
    std::vector<AstNode*>               allocatedNodes;

   public:
    ~ASTContext();

    template <
        typename T, typename... Args,
        typename = typename std::enable_if<std::is_convertible_v<T*, AstNode*>>>
    T* Make(Args&&... args) {
        void* ptr  = memoryPool.allocate(sizeof(T), alignof(T));
        T*    node = new (ptr) T(std::forward<Args>(args)...);
        allocatedNodes.push_back(node);
        return node;
    }
};
}  // namespace sysy
