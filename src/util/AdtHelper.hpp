#pragma once

#include <type_traits>
#include <utility>
#include <variant>

#include "util/lambda_overload.hpp"

#define INJECT_ADT_BOILERPLATE(ClassName, ...)                               \
   private:                                                                  \
    using State = std::variant<__VA_ARGS__>;                                 \
    State m_state;                                                           \
                                                                             \
   public:                                                                   \
    template <typename T,                                                    \
              typename =                                                     \
                  std::enable_if_t<std::is_constructible_v<State, T&&>>>     \
    ClassName(T&& t) : m_state(std::forward<T>(t)) {}                        \
                                                                             \
    template <typename... Callbacks>                                         \
    auto match(Callbacks&&... callbacks) {                                   \
        return std::visit(overloaded{std::forward<Callbacks>(callbacks)...}, \
                          m_state);                                          \
    }                                                                        \
    template <typename... Callbacks>                                         \
    auto match(Callbacks&&... callbacks) const {                             \
        return std::visit(overloaded{std::forward<Callbacks>(callbacks)...}, \
                          m_state);                                          \
    }                                                                        \
                                                                             \
    template <typename T>                                                    \
    auto get() {                                                             \
        return std::get<T>(m_state);                                         \
    }                                                                        \
    template <typename T>                                                    \
    auto get() const {                                                       \
        return std::get<T>(m_state);                                         \
    }                                                                        \
                                                                             \
    operator State&() { return m_state; }                                    \
    operator const State&() const { return m_state; }
