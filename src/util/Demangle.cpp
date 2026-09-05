#include "util/Demangle.hpp"

#include <cstdlib>
#include <memory>

#include <cxxabi.h>

/// Demangle Itanium ABI symbol name using `__cxa_demangle`.
/// @return Smart pointer contained its deleter function.
auto Demangle(const char* symbolName)
    -> std::unique_ptr<const char, void (*)(const void*)> {
    if (!symbolName) symbolName = "";
    int status = 0;

    std::unique_ptr<const char, void (*)(const void*)> demangledName{
        abi::__cxa_demangle(/*mangled_name=*/symbolName,
                            /*output_buffer=*/nullptr,
                            /*length=*/nullptr, &status),
        reinterpret_cast<void (*)(const void*)>(std::free)};

    if (status == 0) {
        return demangledName;
    } else {
        auto nothing = [](const void*) noexcept {};
        return {symbolName, nothing};
    }
}
