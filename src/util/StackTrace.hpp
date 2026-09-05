#pragma once

#include <iostream>
#include <ostream>

/// RAII model implements the installation and uninstallation of exception
/// handler. You should use it as a singleton and place it into main function.
class StackTraceHandler {
   public:
    StackTraceHandler();
    ~StackTraceHandler();

    void PrintExceptionStackTrace(std::ostream& os = std::cerr);

   private:
    void* handle = nullptr;
};
