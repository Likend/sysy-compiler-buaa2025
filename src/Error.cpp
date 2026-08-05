#include "Error.hpp"

using namespace sysy;

std::vector<ErrorInfo> sysy::error_infos;

void sysy::reportError(ErrorInfo::Type error_type, const Token& token,
                       std::string msg) {
    error_infos.push_back(ErrorInfo{error_type, token, std::move(msg)});
}

bool sysy::has_error() { return error_infos.size() != 0; }
