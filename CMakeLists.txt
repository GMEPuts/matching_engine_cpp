cmake_minimum_required(VERSION 3.20)

project(my_project LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(my_project
    src/main.cpp
    src/orderbook.cpp
)

target_include_directories(my_project PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)

target_compile_options(my_project PRIVATE
    -Wall -Wextra -Wpedantic
)