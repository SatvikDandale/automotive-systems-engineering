cmake_minimum_required(VERSION 3.16)
project(unit1_0_4 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile_commands.json so clang-tidy knows exact flags & C++17 standard.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ENABLE_TSAN "Enable ThreadSanitizer (disable for false-sharing benchmark)" ON)

find_package(Threads REQUIRED)

add_executable(unit1_0_4 main.cpp)
target_link_libraries(unit1_0_4 PRIVATE Threads::Threads)
target_compile_options(unit1_0_4 PRIVATE
    -Wall -Wextra -Wconversion -Wsign-conversion -Wshadow -Werror
    -O2 -g -fno-omit-frame-pointer
)

if(ENABLE_TSAN)
    target_compile_options(unit1_0_4 PRIVATE -fsanitize=thread)
    target_link_options(unit1_0_4 PRIVATE -fsanitize=thread)
endif()
