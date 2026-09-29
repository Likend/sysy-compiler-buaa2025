#include "Token.hpp"

#include <cstdint>

#include "util/assert.hpp"

using namespace sysy;

int32_t Token::evaluateIntLiteral() const {
    switch (type) {
        case Type::INTCON: {
            int32_t result = 0;
            for (char c : content) {
                result = result * 10 + (c - '0');
            }
            return result;
        }
        case Type::CHARCON: {
            if (content[1] == '\\') {
                switch (content[2]) {
                        // clang-format off
                    case 'a': return static_cast<int32_t>('\a');
                    case 'b': return static_cast<int32_t>('\b');
                    case 'f': return static_cast<int32_t>('\f');
                    case 'n': return static_cast<int32_t>('\n');
                    case 'r': return static_cast<int32_t>('\r');
                    case 't': return static_cast<int32_t>('\t');
                    case 'v': return static_cast<int32_t>('\v');
                    case '0': return static_cast<int32_t>('\0');
                        // clang-format on
                    case '\\':
                    case '\'':
                    case '\"':
                    case '\?':
                    default:
                        return static_cast<int32_t>(content[2]);
                }
            } else {
                return static_cast<int32_t>(content[1]);
            }
        }

            DEFAULT_UNREACHABLE();
    }
}

std::string Token::evaluateStrLiteral() const {
    ASSERT(type == Type::STRCON);
    ASSERT(content.length() >= 2);
    ASSERT(content.front() == '"');
    ASSERT(content.back() == '"');

    std::string str;
    bool        escape = false;
    for (char c : content.substr(1, content.size() - 2)) {
        if (!escape) {
            if (c == '\\')
                escape = true;
            else
                str.push_back(c);
        } else if (escape) {
            switch (c) {
                    // clang-format off
                case 'a': str.push_back('\a'); break;
                case 'b': str.push_back('\b'); break;
                case 'f': str.push_back('\f'); break;
                case 'n': str.push_back('\n'); break;
                case 'r': str.push_back('\r'); break;
                case 't': str.push_back('\t'); break;
                case 'v': str.push_back('\v'); break;
                case '0': str.push_back('\0'); break;
                    // clang-format on
                case '\\':
                case '\'':
                case '\"':
                case '\?':
                default:
                    str.push_back(c);
            }
        }
    }
    return str;
}

std::string_view sysy::token_type_name(Token::Type type) {
    switch (type) {
#define HANDEL_CONSTANT_KEYWORD(X) \
    case Token::Type::X:           \
        return #X;
#define HANDLE_RESERVED_KEYWORD(X, V) \
    case Token::Type::X:              \
        return #X;
#define HANDLE_DELIMITER_KEYWORDS(X, V) \
    case Token::Type::X:                \
        return #X;

        EXPAND_CONSTANT_KEYWORDS
        EXPAND_RESERVED_KEYWORDS
        EXPAND_DELIMITER_KEYWORDS

#undef HANDEL_CONSTANT_KEYWORD
#undef HANDLE_RESERVED_KEYWORD
#undef HANDLE_DELIMITER_KEYWORDS

        case Token::Type::NONE:
        case Token::Type::ERROR:
            UNREACHABLE();
    }
    UNREACHABLE();
}

#define HANDLE_RESERVED_KEYWORD(X, V) {V, Token::Type::X},
const std::unordered_map<std::string_view, Token::Type>
    sysy::RESERVED_KEYWORDS_MAP = {EXPAND_RESERVED_KEYWORDS};
#undef HANDLE_RESERVED_KEYWORD

std::ostream& sysy::operator<<(std::ostream& os, Token::Type type) {
    if (type == Token::Type::ERROR)
        return os << "ERROR TOKEN!";
    else if (type != Token::Type::NONE)
        return os << token_type_name(type);
    else
        return os;
}
