cmake_minimum_required(VERSION 3.16)
project(unit1_2_3_hazard_trigger LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(hazard_trigger hazard_trigger.cpp)
target_compile_options(hazard_trigger PRIVATE -Wall -Wextra -Wconversion -Werror)
