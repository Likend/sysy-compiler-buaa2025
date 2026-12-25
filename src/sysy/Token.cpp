#include "Token.hpp"

#include <cstdint>

#include "util/assert.hpp"

using namespace sysy;

using u32 = std::uint32_t;
using i32 = std::int32_t;

i32 Token::evaluateIntLiteral() const {
    switch (type) {
        case Type::INTCON: {
            i32 result = 0;
            for (char c : content) {
                result = result * 10 + (c - '0');
            }
            return result;
        }
        case Type::CHARCON: {
            if (content[1] == '\\') {
                switch (content[2]) {
                        // clang-format off
                    case 'a': return static_cast<i32>('\a');
                    case 'b': return static_cast<i32>('\b');
                    case 'f': return static_cast<i32>('\f');
                    case 'n': return static_cast<i32>('\n');
                    case 'r': return static_cast<i32>('\r');
                    case 't': return static_cast<i32>('\t');
                    case 'v': return static_cast<i32>('\v');
                    case '0': return static_cast<i32>('\0');
                        // clang-format on
                    case '\\':
                    case '\'':
                    case '\"':
                    case '\?':
                    default:
                        return static_cast<i32>(content[2]);
                }
            } else {
                return static_cast<i32>(content[1]);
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
            escape = false;
        }
    }
    return str;
}

static bool TypeIsError(Token::Type type) {
    return static_cast<u32>(type) & static_cast<u32>(Token::Type::ERROR);
}
static Token::Type TypeGetInfer(Token::Type type) {
    return static_cast<Token::Type>(static_cast<u32>(type) &
                                    ~static_cast<u32>(Token::Type::ERROR));
}

bool Token::isError() const { return TypeIsError(type); }

auto Token::getInferType() const -> Type { return TypeGetInfer(type); }

auto Token::buildType(Type inferType, bool isError) -> Type {
    u32 type_value =
        static_cast<u32>(inferType) | (static_cast<u32>(isError) << 31);
    return static_cast<Type>(type_value);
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
    if (TypeIsError(type)) os << "ERROR_";
    if (type != Token::Type::NONE)
        os << token_type_name(TypeGetInfer(type));
    else
        os << "NONE";
    return os;
}
