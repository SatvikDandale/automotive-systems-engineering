cmake_minimum_required(VERSION 3.16)
project(unit1_2_1_sensor_cli LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(sensor_cli sensor_cli.cpp)
target_compile_options(sensor_cli PRIVATE -Wall -Wextra -Wconversion -Werror)
