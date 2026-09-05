#pragma once

#include <memory>

/// Demangle Itanium ABI symbol name using `__cxa_demangle`.
/// @return Smart pointer contained its deleter function.
std::unique_ptr<const char, void (*)(const void*)> Demangle(
    const char* symbolName);
