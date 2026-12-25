cmake_minimum_required(VERSION 3.16)
project(unit1_0_1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF) # Pure ISO C++17, no GNU extensions

option(ENABLE_SANITIZERS "Enable ASan and UBSan" ON)

add_executable(unit1_0_1 main.cpp)

target_compile_options(unit1_0_1 PRIVATE
    -Wall -Wextra -Wconversion -Wsign-conversion -Wshadow -Werror
    -g -O1 -fno-omit-frame-pointer
)

if(ENABLE_SANITIZERS)
    target_compile_options(unit1_0_1 PRIVATE -fsanitize=address,undefined)
    target_link_options(unit1_0_1 PRIVATE -fsanitize=address,undefined)
endif()
