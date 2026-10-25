#pragma once

#include <functional>
#include <memory>
#include <ostream>
#include <string_view>
#include <utility>
#include <variant>

#include "sysy/Lexer.hpp"
#include "sysy/Token.hpp"
#include "util/assert.hpp"
#include "util/iterator_transform.hpp"
#include "util/lambda_overload.hpp"
#include "util/scope_hash_set.hpp"

namespace sysy {
struct CSTNode {
    enum class Type : int {
        COMP_UNIT,
        DECL,
        CONST_DECL,
        CONST_DEF,
        CONST_INIT_VAL,
        VAR_DECL,
        VAR_DEF,
        INIT_VAL,
        FUNC_DEF,
        MAIN_FUNC_DEF,
        FUNC_TYPE,
        FUNC_PARAMS,
        FUNC_PARAM,
        BTYPE,
        BLOCK,
        STMT,
        // FOR_STMT,
        EXP,
        COND,
        L_VAL,
        PRIMARY_EXP,
        NUMBER,
        UNARY_EXP,
        UNARY_OP,
        FUNC_RPARAMS,
        MUL_EXP,
        ADD_EXP,
        REL_EXP,
        EQ_EXP,
        LAND_EXP,
        LOR_EXP,
        CONST_EXP,
        CASE_STMT,
    } type;

    CSTNode() = default;
    CSTNode(Type type) : type(type) {};

   private:
    using CstNodePtr = std::unique_ptr<CSTNode>;
    using Element    = std::variant<CstNodePtr, Token>;
    using ElementKey = std::variant<CSTNode::Type, Token::Type>;

    static inline ElementKey element_key(const Element& element) {
        return std::visit(
            overloaded{
                [](const CstNodePtr& node) { return ElementKey{node->type}; },
                [](const Token& token) {
                    return ElementKey{token.getInferType()};
                }},
            element);
    }

    struct MapHash {
        std::size_t operator()(const ElementKey& key) const {
            return std::hash<ElementKey>{}(key);
        }
        std::size_t operator()(const Element& child_node) const {
            return this->operator()(element_key(child_node));
        }
    };

    struct MapPred {
        bool operator()(const ElementKey& a, const ElementKey& b) const {
            return a == b;
        }
        bool operator()(const ElementKey& a, const Element& b) const {
            return this->operator()(a, element_key(b));
        }
        bool operator()(const Element& a, const ElementKey& b) const {
            return this->operator()(element_key(a), b);
        }
        bool operator()(const Element& a, const Element& b) const {
            return this->operator()(element_key(a), element_key(b));
        }
    };

    using SetType = ScopeHashSet<Element, MapHash, MapPred, true>;
    SetType set;

   public:
    std::size_t size() const { return set.size(); }
    bool        empty() const { return set.empty(); }

    void insert(Element value) { set.insert(std::move(value)); }

    template <typename... Args>
    void emplace_back(Args&&... args) {
        return set.emplace_back(std::forward<Args>(args)...);
    }

    using ScopeMarker = SetType::ScopeMarker;
    ScopeMarker get_scope_marker() const { return set.get_scope_marker(); }
    void        pop_scope(ScopeMarker marker) { set.pop_scope(marker); }

    using iterator = SetType::iterator;
    iterator begin() const { return set.begin(); }
    iterator end() const { return set.end(); }

    const Token* get(Token::Type type) const {
        if (auto it = set.find(ElementKey{type}); it != set.end())
            return &std::get<Token>(*it);
        else
            return nullptr;
    }

    const CSTNode* get(CSTNode::Type type) const {
        if (auto it = set.find(ElementKey{type}); it != set.end())
            return std::get<CstNodePtr>(*it).get();
        else
            return nullptr;
    }

    const Token& operator[](Token::Type type) const {
        return *NOT_NULL(get(type));
    }
    const CSTNode& operator[](CSTNode::Type type) const {
        return *NOT_NULL(get(type));
    }

    struct TokenEqualRange {
        SetType::EqualRange<ElementKey> inner_range;
        struct iterator
            : iterator_transform<iterator, decltype(inner_range)::iterator,
                                 const Token> {
            const Token& transform(const Element& elem) {
                return std::get<Token>(elem);
            }
        };

        iterator begin() const { return {inner_range.begin()}; }
        iterator end() const { return {inner_range.end()}; }
    };

    struct CSTNodeEqualRange {
        SetType::EqualRange<ElementKey> inner_range;
        struct iterator
            : iterator_transform<iterator, decltype(inner_range)::iterator,
                                 const CSTNode> {
            const CSTNode& transform(const Element& elem) {
                return *std::get<CstNodePtr>(elem);
            }
        };

        iterator begin() const { return {inner_range.begin()}; }
        iterator end() const { return {inner_range.end()}; }
    };

    TokenEqualRange equal_range(Token::Type type) const {
        return {set.equal_range(ElementKey{type})};
    }
    CSTNodeEqualRange equal_range(CSTNode::Type type) const {
        return {set.equal_range(ElementKey{type})};
    }

    const Token* firstToken() const;
};

[[nodiscard]] std::string_view CSTNode_type_name(CSTNode::Type type);

std::ostream& operator<<(std::ostream& os, CSTNode::Type type);
std::ostream& operator<<(std::ostream& os, const CSTNode& node);

std::unique_ptr<CSTNode> parse_grammer(Lexer::iterator& it);
}  // namespace sysy
