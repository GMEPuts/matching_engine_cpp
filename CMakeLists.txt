cmake_minimum_required(VERSION 3.20)

project(my_project LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# OrderBookSide<P> stays header-only (genuine template: include/orderbook.hpp + .tpp).
# The matching engine and exchange are now plain classes with their bodies in .cpp.
add_executable(my_project
    src/main.cpp
    src/risk_engine.cpp
    src/matching_engine.cpp
    src/exchange.cpp
)

target_include_directories(my_project PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)

target_compile_options(my_project PRIVATE
    -Wall -Wextra -Wpedantic
)