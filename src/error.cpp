#include "error.hpp"

std::vector<ErrorInfo> error_infos;

void reportError(ErrorInfo::Type error_type, const Token& token,
                 std::string msg) {
    error_infos.push_back(ErrorInfo{error_type, token, std::move(msg)});
}

bool has_error() { return error_infos.size() != 0; }
