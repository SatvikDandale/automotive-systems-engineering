cmake_minimum_required(VERSION 3.16)
project(unit1_0_5a LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(unit1_0_5a main.cpp)
target_compile_options(unit1_0_5a PRIVATE
    -Wall -Wextra -Wconversion -Wsign-conversion -Wshadow -Werror
    -g -O1
)
