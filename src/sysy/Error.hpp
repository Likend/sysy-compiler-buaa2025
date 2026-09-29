#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "sysy/Token.hpp"

namespace sysy {

constexpr uint32_t operator""_multichar(const char* str, std::size_t len) {
    uint32_t result = 0;
    for (std::size_t i = 0; i < len && i < 4; ++i) {
        result |= static_cast<uint32_t>(str[i]) << i * 8;
    }
    return result;
}

struct ErrorInfo {
    enum class Type : std::int32_t {
        ERROR_TOKEN                     = "a"_multichar,
        REDEFINED_IDENT                 = "b"_multichar,
        UNDEFINED_IDENT                 = "c"_multichar,
        FUNC_ARG_COUNT_MISMATCH         = "d"_multichar,
        TYPECHECK_ARGS_INCOMPATIBLE     = "eA"_multichar,
        TYPECHECK_CALL_NOT_A_FUNCTION   = "eB"_multichar,
        TYPECHECK_SUBSCRIPT_VALUE       = "eC"_multichar,
        TYPECHECK_SUBSCRIPT_NOT_INTEGER = "eD"_multichar,
        TYPECHECK_INVALID_OPERANDS      = "eE"_multichar,
        TYPECHECK_UNARY_EXPR            = "eF"_multichar,
        TYPECHECK_RETURN                = "eG"_multichar,
        RETURN_MISMATCH                 = "f"_multichar,
        MISSING_RETURN                  = "g"_multichar,
        CONST_ASSIGNMENT                = "h"_multichar,
        MISSING_SEMICOLON               = "i"_multichar,
        MISSING_RPAREN                  = "j"_multichar,
        MISSING_RBRACKET                = "k"_multichar,
        BREAK_CONTINUE_OUT_OF_LOOP      = "m"_multichar,
        DUPLICATE_SWITCH_TAG            = "n"_multichar,
        INVALID_LVALUE_EVAL             = "A"_multichar,
        PRINTF_INCOMPLETE_SPECIFIER     = "PS1"_multichar,
        PRINTF_INVALID_SPEDIFIER        = "PS2"_multichar,
        PRINTF_INSUFFICIENT_ARGS        = "l1"_multichar,
        PRINTF_EXTRA_ARGS               = "l2"_multichar,
    };
    Type        type;
    Token       token;
    std::string msg;
};

std::ostream& operator<<(std::ostream& os, ErrorInfo::Type);

extern std::vector<ErrorInfo> error_infos;

void reportError(ErrorInfo::Type error_type, const Token& token,
                 std::string msg);

bool has_error();
}  // namespace sysy
