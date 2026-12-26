cmake_minimum_required(VERSION 3.16)
project(mockd LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_executable(mockd mockd.cpp)
target_link_libraries(mockd PRIVATE Threads::Threads)
# Keep optimization/debug flags controlled by -DCMAKE_BUILD_TYPE (or Yocto CFLAGS)
# so Yocto Scarthgap's default -D_FORTIFY_SOURCE=2 doesn't clash with -O0 + -Werror!
target_compile_options(mockd PRIVATE
    -Wall -Wextra -Wconversion -Wsign-conversion -Wshadow -Werror
)

install(TARGETS mockd RUNTIME DESTINATION bin)
