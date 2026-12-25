cmake_minimum_required(VERSION 3.16)
project(unit1_0_2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(unit1_0_2 main.cpp)

# Deliberately NO sanitizers and -O0 here so ELF sections, disassembly,
# and native gdb local-variable inspection stay clean and uncluttered.
target_compile_options(unit1_0_2 PRIVATE
    -Wall -Wextra -Wconversion -Wsign-conversion -Wshadow -Werror
    -g -O0
)
