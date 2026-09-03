#pragma once

#include <vector>

#include "Token.hpp"

namespace sysy {
struct ErrorInfo {
    enum class Type : char {
        ERROR_TOKEN                     = 'a',
        REDEFINED_IDENT                 = 'b',
        UNDEFINED_IDENT                 = 'c',
        FUNC_ARG_COUNT_MISMATCH         = 'd',
        FUNC_ARG_TYPE_MISMATCH          = 'e',
        RETURN_MISMATCH                 = 'f',
        MISSING_RETURN                  = 'g',
        CONST_ASSIGNMENT                = 'h',
        MISSING_SEMICOLON               = 'i',
        MISSING_RPAREN                  = 'j',
        MISSING_RBRACKET                = 'k',
        PRINTF_FORMAT_MISMATCH          = 'l',
        BREAK_CONTINUE_OUT_OF_LOOP      = 'm',
        INVALID_LVALUE_EVAL             = 'A',
        TYPECHECK_CALL_NOT_A_FUNCTION   = 'B',
        TYPECHECK_SUBSCRIPT_VALUE       = 'C',
        TYPECHECK_SUBSCRIPT_NOT_INTEGER = 'D',
        TYPECHECK_INVALID_OPERANDS,
        TYPECHECK_UNARY_EXPR,
        PRINTF_INVALID_STRING,
        PRINTF_MISSING_ARGS,
        PRINTF_WRONG_FORMAT_CODE,

    };
    Type        type;
    Token       token;
    std::string msg;
};

extern std::vector<ErrorInfo> error_infos;

void reportError(ErrorInfo::Type error_type, const Token& token,
                 std::string msg);

bool has_error();
}  // namespace sysy
