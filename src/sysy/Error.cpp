#include "sysy/Error.hpp"

#include <cstdint>

using namespace sysy;

std::vector<ErrorInfo> sysy::error_infos;

using std::int32_t;

std::ostream& sysy::operator<<(std::ostream& os, ErrorInfo::Type type) {
    auto value = static_cast<int32_t>(type);
#ifdef NDEBUG
    os << static_cast<char>(value & 0xFF);
#else
    for (int i = 0; i < 4; i++) {
        char ch = static_cast<char>((value >> (i * 8)) & 0xFF);
        if (ch == 0) break;
        os << static_cast<char>(ch);
    }
#endif
    return os;
};

void sysy::reportError(ErrorInfo::Type error_type, const Token& token,
                       std::string msg) {
    error_infos.push_back(ErrorInfo{error_type, token, std::move(msg)});
}

bool sysy::has_error() { return error_infos.size() != 0; }
