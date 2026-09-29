#pragma once

#include <cstddef>
#include <functional>
#include <stack>
#include <string>
#include <string_view>

#include "util/scope_hash_set.hpp"

namespace sysy {
template <typename SymbolAttr>
class SymbolTable {
   public:
    struct Record {
        std::string name;         ///< 符号名称
        SymbolAttr  attr;         ///< 符号属性
        std::size_t scope_level;  ///< 作用域层级
    };

    SymbolTable() { scope_boundaries.push(set.get_scope_marker()); }

    /// @brief 获取当前作用域层级
    /// @return 当前作用域层级（全局作用域为0）
    std::size_t current_scope_level() const {
        return scope_boundaries.size() - 1;
    }

    void push_scope() {
        auto marker = set.get_scope_marker();
        scope_boundaries.push(marker);
    }
    void pop_scope() {
        // 检查是否可以弹出作用域（不能弹出全局作用域）
        if (current_scope_level() == 0) {
            throw std::runtime_error("Cannot pop the global scope");
        }
        auto marker = scope_boundaries.top();
        set.pop_scope(marker);
        scope_boundaries.pop();
    }

    /// @brief 查找符号（在所有作用域中）
    /// @param symbol_name 符号名称
    /// @return 如果找到, 则返回符号属性SymbolAttr和所在的层级
    const Record* find(std::string_view symbol_name) const {
        if (auto it = set.find(symbol_name); it != set.end()) {
            return &(*it);
        }
        return nullptr;
    }

    /// @brief 检查符号是否在当前作用域中已存在
    /// @param symbol_name 符号名称
    /// @return 是否存在
    bool exist_in_scope(std::string_view symbol_name) const {
        const Record* record = find(symbol_name);
        return record && record->scope_level == current_scope_level();
    }

    /// @brief 尝试添加符号到当前作用域
    /// @param symbol_name 符号名称
    ///                    (注意: 要求调用方保证字符串生命周期超过符号表对象)
    /// @param symbol_attr 符号属性
    /// @return 是否添加成功（如果已存在则失败）
    SymbolAttr& try_add_symbol(std::string_view symbol_name,
                               SymbolAttr       symbol_attr) {
        // 创建新节点
        Record record{std::string(symbol_name), std::move(symbol_attr),
                      current_scope_level()};
        auto&  ref = set.insert(std::move(record));
        // do not modify ref.name
        return ref.attr;
    }

   private:
    struct Hash {
        std::size_t operator()(const std::string_view& name) const {
            return std::hash<std::string_view>{}(name);
        }
        std::size_t operator()(const Record& node) const {
            return this->operator()(node.name);
        };
    };

    struct Pred {
        bool operator()(const std::string_view& a,
                        const std::string_view& b) const {
            return a == b;
        }
        bool operator()(const std::string_view& a, const Record& b) const {
            return this->operator()(a, b.name);
        }
        bool operator()(const Record& a, const std::string_view& b) const {
            return this->operator()(a.name, b);
        }
        bool operator()(const Record& a, const Record& b) const {
            return this->operator()(a.name, b.name);
        }
    };

    ScopeHashSet<Record, Hash, Pred> set;

    using ScopeMarker = typename ScopeHashSet<Record, Hash, Pred>::ScopeMarker;
    std::stack<ScopeMarker> scope_boundaries;
};
}  // namespace sysy
