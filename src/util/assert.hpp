#pragma once

#include <cstddef>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string_view>

template <typename... Arg>
[[noreturn]] static inline void assert_throw(std::string_view func_name,
                                             std::string_view file_name,
                                             size_t           file_line,
                                             const Arg&... args) {
    std::stringstream ss;
    ((ss << args << ' '), ...);
    ss << '(' << func_name << " @ " << file_name << ':' << file_line << ')';
    throw std::runtime_error(ss.str());
}

template <typename T, typename... Arg>
static inline T assert_with(T&& exp, std::string_view func_name,
                            std::string_view file_name, size_t file_line,
                            const Arg&... args) {
    if (exp) {
        return exp;
    } else {
        assert_throw(func_name, file_name, file_line, args...);
    }
}

#define ANNOTATE_LOCATION __FUNCTION__, __FILE__, __LINE__
#define ASSERT_WITH(x, ...) assert_with(x, ANNOTATE_LOCATION, __VA_ARGS__)

#define ASSERT(x) ASSERT_WITH(x, #x " assert failed!")
#define NOT_NULL(x) ASSERT_WITH(x, #x " is null")
#define UNREACHABLE() assert_throw(ANNOTATE_LOCATION, "Unreachable!");

#define DEFAULT_UNREACHABLE() \
    default:                  \
        UNREACHABLE()
