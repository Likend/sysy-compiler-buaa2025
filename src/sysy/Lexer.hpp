#pragma once

#include <cassert>
#include <iterator>
#include <string_view>

#include "sysy/Token.hpp"

namespace sysy {
class Lexer {
   public:
    explicit constexpr Lexer(std::string_view src) : src(src) {};

   private:
    class TokenIterator;

   public:
    using iterator = TokenIterator;
    iterator begin() { return TokenIterator{src, src.cbegin()}; }
    iterator end() { return TokenIterator{}; }

   private:
    using It = std::string_view::const_iterator;
    std::string_view src;

    class TokenIterator {
       public:
        using iterator_category = std::forward_iterator_tag;
        using value_type        = Token;
        using reference_type    = const value_type&;
        using difference_type   = std::ptrdiff_t;
        using pointer_type      = const Token*;

       private:
        // Lexer* lexer;
        std::string_view src;

        It          it;
        std::size_t col  = 1;
        std::size_t line = 1;
        Token       tok;

       public:
        TokenIterator() = default;

        TokenIterator(std::string_view src, It start) : src(src), it(start) {
            do {
                tok = get_next_token();
            } while (tok.getInferType() == Token::Type::COMMENT ||
                     tok.getInferType() == Token::Type::WHITESPACE);
        }

        TokenIterator(const TokenIterator& other) = default;
        TokenIterator(TokenIterator&& other)      = default;

        TokenIterator& operator=(const TokenIterator&) = default;
        TokenIterator& operator=(TokenIterator&&)      = default;

        reference_type operator*() const noexcept { return tok; }
        pointer_type   operator->() const noexcept { return &tok; }

        TokenIterator& operator++() noexcept {
            do {
                tok = get_next_token();
            } while (tok.getInferType() == Token::Type::COMMENT ||
                     tok.getInferType() == Token::Type::WHITESPACE);
            return *this;
        }

        TokenIterator operator++(int) noexcept {
            auto temp = *this;
            ++(*this);
            return temp;
        }

        bool operator==(const TokenIterator& other) const noexcept {
            if (tok.getInferType() != other.tok.getInferType()) return false;
            if (tok.content.size() != other.tok.content.size()) return false;
            if (tok.content.empty()) return true;
            return tok.content.data() == other.tok.content.data();
        }

        bool operator!=(const TokenIterator& other) const noexcept {
            return !this->operator==(other);
        }

       private:
        Token get_next_token();
    };
    // static_assert(std::forward_iterator<Iterator>); // C++20
};
}  // namespace sysy
