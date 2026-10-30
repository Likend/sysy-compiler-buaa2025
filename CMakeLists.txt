cmake_minimum_required(VERSION 3.24)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Choose the type of build." FORCE)
endif()

if(CMAKE_BUILD_TYPE AND (CMAKE_BUILD_TYPE STREQUAL "Debug"))
    add_compile_options(-Wall -Wextra -Wpedantic -Werror)
endif()

project(Compiler)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_COLOR_DIAGNOSTICS ON)

if (WIN32 AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    # 生成 CodeView (PDB) 调试格式
    add_compile_options(-gcodeview)
    # 通知 lld 链接器生成对应的 .pdb 文件
    add_link_options(-Wl,--pdb=)
    add_compile_options(-gdwarf) # For LLDB
endif()

if(UNIX AND NOT APPLE)
    add_link_options(-rdynamic)
endif()

include_directories(src)

# find_package(LLVM REQUIRED CONFIG)

# include_directories(${LLVM_INCLUDE_DIRS})
# link_directories(${LLVM_LIBRARY_DIRS})

# llvm_map_components_to_libnames(
#     LLVM_LINK_LIBS
#     Core IRReader Support Analysis Target
# )

file(GLOB_RECURSE SRCS src/*.cpp)
list(REMOVE_ITEM SRCS src/Main.cpp)

add_library(Compiler_lib STATIC ${SRCS})
target_compile_definitions(Compiler_lib PRIVATE DEBUG_TOKEN_TYPE_NAME)
# target_link_libraries(Compiler_lib PRIVATE ${LLVM_LINK_LIBS})


add_executable(Compiler src/Main.cpp)
target_link_libraries(Compiler Compiler_lib)
if(WIN32)
    target_link_libraries(Compiler Dbghelp)
endif()
# if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
#     target_link_options(Compiler PRIVATE
#         "-static-libgcc"
#         "-static-libstdc++"
#         "-Wl,--wrap=__cxa_throw")
# endif()

target_compile_definitions(Compiler PRIVATE DEBUG_TOKEN_TYPE_NAME)

option(BUILD_TESTING "Build unit tests" OFF) # 定义选项，默认为 OFF（不构建测试）
if(BUILD_TESTING)
    add_subdirectory(test)
endif()
