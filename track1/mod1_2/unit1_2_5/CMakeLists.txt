cmake_minimum_required(VERSION 3.16)
project(unit1_2_5_rt_harness LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(rt_harness rt_harness.cpp)
target_include_directories(rt_harness PRIVATE ../unit1_2_3)
target_compile_options(rt_harness PRIVATE -Wall -Wextra -Wconversion -Werror)
