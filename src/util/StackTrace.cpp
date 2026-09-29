#include "util/StackTrace.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <iostream>

#include "util/Demangle.hpp"

static constexpr std::size_t stackMaxDepth = 256;

#ifdef _WIN32
// Windows implemetation.
// This part realizes a stack trace handler using VEU (Vectored Exception
// Handling), and obtain symbol names by DbgHelp.

#include <windows.h>
// windows.h must be included before dbghelp.h
#include <dbghelp.h>

static thread_local std::array<DWORD64, stackMaxDepth> framesStorage{};

static thread_local DWORD exceptionCodeStorage = 0;

/// Lazy initialization helper for DbgHelp symbol engine.
static void InitializeSym() {
    static bool symInit = false;

    HANDLE process = GetCurrentProcess();
    if (!symInit) {
        SymInitialize(process, nullptr, TRUE);
        SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME);
        symInit = true;
    }
}

/// Capture stack address from exception context record.
/// @param ctx Copied exception context register frame.
static void RestoreStack(CONTEXT ctx) {
    HANDLE process = GetCurrentProcess();
    HANDLE thread  = GetCurrentThread();

    STACKFRAME64 frame = {};
#if defined(_M_AMD64) || defined(__x86_64__)
    DWORD machineType      = IMAGE_FILE_MACHINE_AMD64;
    frame.AddrPC.Offset    = ctx.Rip;
    frame.AddrPC.Mode      = AddrModeFlat;
    frame.AddrFrame.Offset = ctx.Rbp;
    frame.AddrFrame.Mode   = AddrModeFlat;
    frame.AddrStack.Offset = ctx.Rsp;
    frame.AddrStack.Mode   = AddrModeFlat;
#else
    DWORD machineType      = IMAGE_FILE_MACHINE_I386;
    frame.AddrPC.Offset    = ctx.Eip;
    frame.AddrPC.Mode      = AddrModeFlat;
    frame.AddrFrame.Offset = ctx.Ebp;
    frame.AddrFrame.Mode   = AddrModeFlat;
    frame.AddrStack.Offset = ctx.Esp;
    frame.AddrStack.Mode   = AddrModeFlat;
#endif

    unsigned stackDepth = 0;

    while (StackWalk64(machineType, process, thread, &frame, &ctx,
                       /*ReadMemoryRoutine=*/nullptr,
                       /*FunctionTableAccessRoutine=*/SymFunctionTableAccess64,
                       /*GetModuleBaseRoutine=*/SymGetModuleBase64,
                       /*TranslateAddress=*/nullptr)) {
        if (frame.AddrPC.Offset == 0 || stackDepth >= stackMaxDepth) break;
        framesStorage[stackDepth] = frame.AddrPC.Offset;
        stackDepth++;
    }
    if (stackDepth < stackMaxDepth) {
        framesStorage[stackDepth] = 0;
    }
}

/// Resolve recorded addresses to symbolic frames and print to destination.
static void PrintStackInfo(std::ostream& os = std::cerr) {
    os << "Exception occured: 0x" << std::hex << exceptionCodeStorage
       << std::dec << std::endl;

    if (framesStorage[0] == 0) {
        os << "No stack trace info is stored." << std::endl;
        return;
    }

    HANDLE process = GetCurrentProcess();

    char  buffer[sizeof(SYMBOL_INFO) + MAX_SYM_NAME * sizeof(TCHAR)];
    auto* symbol         = reinterpret_cast<PSYMBOL_INFO>(buffer);
    symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
    symbol->MaxNameLen   = MAX_SYM_NAME;

    IMAGEHLP_LINE64 line;
    line.SizeOfStruct = sizeof(IMAGEHLP_LINE64);

    for (std::size_t i = 0; i < stackMaxDepth; i++) {
        DWORD64 addr = framesStorage[i];
        if (addr == 0) break;
        DWORD displacement = 0;

        // Print address
        os << "  " << i << ": [0x" << std::hex << addr << std::dec << ']';
        if (SymFromAddr(process, addr, /*Displacement=*/nullptr, symbol)) {
            // Print function name (demangled if possible)
            os << ' ' << Demangle(symbol->Name).get();
            // Print source location if possible
            if (SymGetLineFromAddr64(process, addr, &displacement, &line)) {
                if (displacement != 0) {
                    os << " + 0x" << std::hex << displacement << std::dec;
                }
                os << " (" << line.FileName << ':' << line.LineNumber << ')';
            }
        }
        os << std::endl;
    }
    os << std::dec;
}

/// Vectored exception filter to intercept faults and unwinding records.
static LONG WINAPI GlobalExceptionHandler(PEXCEPTION_POINTERS pExceptionInfo) {
    DWORD code = pExceptionInfo->ExceptionRecord->ExceptionCode;

    bool printException;

    switch (code) {
        // Debugger or Framework Internal Notifications
        // These exceptions are not fatal.
        case 0x40010006:  // DBG_PRINTEXCEPTION_C (Raised by OutputDebugStringA)
        case 0x4001000A:  // DBG_PRINTEXCEPTION_W (Raised by OutputDebugStringW)
        case 0x406D1388:  // MS_VC_EXCEPTION (Used by MSVC/debugger to set
                          // thread names)
        case 0x40010005:  // DBG_CONTROL_C (Ctrl+C pressed in console)
        case 0x21474343:  // "!GCC" - libunwind phase 2 (cleanup/forced
                          // unwinding)
            return EXCEPTION_CONTINUE_SEARCH;

        // Fatal error
        case EXCEPTION_STACK_OVERFLOW:
            std::cerr << "Exception occured: Stack overflow!";
            return EXCEPTION_CONTINUE_SEARCH;

        // Standard C++ Language Exceptions
        // Raised by language-level try-catch blocks.
        case 0x20474343:  // " GCC" - libunwind/libc++ standard C++ exception
                          // (Clang/MinGW)
        case 0xE06D7363:  // ".msc" - MSVC C++ exception
            printException = false;
            break;

        // Hardware Faults or System Signals
        default:
            printException = true;
    }

    exceptionCodeStorage = code;
    RestoreStack(*pExceptionInfo->ContextRecord);

    if (printException) {
        PrintStackInfo();
    }

    // Windows will find the next exception handler.
    return EXCEPTION_CONTINUE_SEARCH;
}

StackTraceHandler::StackTraceHandler() {
    InitializeSym();
    handle = AddVectoredExceptionHandler(1, GlobalExceptionHandler);
}

StackTraceHandler::~StackTraceHandler() {
    RemoveVectoredExceptionHandler(handle);
}

void StackTraceHandler::PrintExceptionStackTrace(std::ostream& os) {
    PrintStackInfo(os);
}

#else
// POSIX implementaion
// Using singles, dlfcn and __cxa_throw

#include <cstring>
#include <typeinfo>

#include <dlfcn.h>
#include <execinfo.h>
#include <signal.h>
#include <unistd.h>

static thread_local std::array<void*, stackMaxDepth> framesStorage{};

static thread_local int exceptionCodeStorage = 0;

static void RecordPosixStack(int skipFrames = 1) {
    void* rawFrames[stackMaxDepth];
    int   size = backtrace(rawFrames, static_cast<int>(stackMaxDepth));

    unsigned stackDepth = 0;
    for (int i = skipFrames; i < size && stackDepth < stackMaxDepth; ++i) {
        framesStorage[stackDepth++] = rawFrames[i];
    }
    if (stackDepth < stackMaxDepth) {
        framesStorage[stackDepth] = nullptr;
    }
}

// <cxxabi.h> should not be included in this file. The declaration of
// `__cxa_throw` in cxxabi.h is difference from here:
// ```
// void __cxa_throw(void* thrown_exception, std::type_info* tinfo, void
// (*dest)(void*))
// ```
//
// This is because in some version of GCC, the internal header
// <ext/concurrence.h> contains
// ```
// extern "C" void __cxa_throw(void* thrown_exception, void* tinfo, void
// (*dest)(void*));
// ```
// If we declare like cxxabi.h, using `std::type_info*` instead of `void*`, the
// compiler would raise an error.

#if defined(__GNUC__) || defined(__clang__)
/// Intercept C++ exception throws to silently snapshot the call stack on
/// Linux/macOS.
extern "C" void __cxa_throw(void* thrown_exception, void* tinfo,
                            void (*dest)(void*)) {
    RecordPosixStack(1);

    using ThrowFuncType = void (*)(void*, void*, void (*)(void*));
    static ThrowFuncType original_cxa_throw = nullptr;
    if (!original_cxa_throw) {
        original_cxa_throw =
            reinterpret_cast<ThrowFuncType>(dlsym(RTLD_NEXT, "__cxa_throw"));
    }
    original_cxa_throw(thrown_exception, tinfo, dest);
    __builtin_unreachable();
}
#endif

static void PrintStackInfo(std::ostream& os = std::cerr) {
    os << "\nException occurred: " << exceptionCodeStorage << std::endl;

    if (framesStorage[0] == nullptr) {
        os << "No stack trace info is stored." << std::endl;
        return;
    }

    for (std::size_t i = 0; i < stackMaxDepth; ++i) {
        void* addr = framesStorage[i];
        if (addr == nullptr) {
            break;
        }

        os << "  " << i << ": [" << addr << ']';

        Dl_info info{};
        if (dladdr(addr, &info) && info.dli_sname != nullptr) {
            os << ' ' << Demangle(info.dli_sname).get();

            auto displacement = reinterpret_cast<uintptr_t>(addr) -
                                reinterpret_cast<uintptr_t>(info.dli_saddr);
            if (displacement != 0) {
                os << " + 0x" << std::hex << displacement << std::dec;
            }

            if (info.dli_fname != nullptr) {
                os << " (" << info.dli_fname << ')';
            }
        }

        os << std::endl;
    }
}

static void PosixSignalHandler(int sig, siginfo_t* /*info*/,
                               void* /*ucontext*/) {
    exceptionCodeStorage = sig;
    RecordPosixStack(2);  // Skip signal trampoline and handler frame.

    std::cerr << "Exception occured: " << strsignal(sig) << " (" << sig << ")"
              << std::endl;
    PrintStackInfo();

    // Reset default handler and re-raise to generate core dump.
    struct sigaction sa{};
    sa.sa_handler = SIG_DFL;
    sigemptyset(&sa.sa_mask);
    sigaction(sig, &sa, nullptr);
    raise(sig);
}

StackTraceHandler::StackTraceHandler() {
    struct sigaction sa{};
    sa.sa_sigaction = PosixSignalHandler;
    sa.sa_flags     = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);

    sigaction(SIGSEGV, &sa, nullptr);
    sigaction(SIGABRT, &sa, nullptr);
    sigaction(SIGFPE, &sa, nullptr);
    sigaction(SIGILL, &sa, nullptr);
    sigaction(SIGBUS, &sa, nullptr);
}

StackTraceHandler::~StackTraceHandler() {
    struct sigaction sa{};
    sa.sa_handler = SIG_DFL;
    sigemptyset(&sa.sa_mask);

    sigaction(SIGSEGV, &sa, nullptr);
    sigaction(SIGABRT, &sa, nullptr);
    sigaction(SIGFPE, &sa, nullptr);
    sigaction(SIGILL, &sa, nullptr);
    sigaction(SIGBUS, &sa, nullptr);
}

void StackTraceHandler::PrintExceptionStackTrace(std::ostream& os) {
    PrintStackInfo(os);
}

#endif
