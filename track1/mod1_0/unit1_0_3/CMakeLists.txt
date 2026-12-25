cmake_minimum_required(VERSION 3.16)
project(unit1_0_3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Main memory & page-fault experiment (no sanitizers so timing/faults stay real)
add_executable(unit1_0_3 main.cpp)
target_compile_options(unit1_0_3 PRIVATE
    -Wall -Wextra -Wconversion -Wsign-conversion -Wshadow -Werror
    -O2 -g
)

# Unit test target for Mode 2 (GoogleTest)
option(BUILD_TESTS "Build gtest suite" OFF)
if(BUILD_TESTS)
    find_package(GTest REQUIRED)
    add_executable(test_pool test_pool.cpp)
    target_compile_options(test_pool PRIVATE
        -Wall -Wextra -Wconversion -Wsign-conversion -Wshadow -Werror
        -g -O1
    )
    target_link_libraries(test_pool PRIVATE GTest::gtest_main)
endif()
