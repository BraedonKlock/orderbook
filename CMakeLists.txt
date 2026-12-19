cmake_minimum_required(VERSION 3.20)

project(OrderBook
    VERSION 0.1.0
    LANGUAGES CXX
)

# C++20
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Threading support
find_package(Threads REQUIRED)

# Order book library
add_library(orderbook STATIC
    src/Order.cpp
    src/OrderBook.cpp
)

# Header files
target_include_directories(orderbook PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Threading
target_link_libraries(orderbook PUBLIC
    Threads::Threads
)

# G++ compiler options
target_compile_options(orderbook PRIVATE
    $<$<CXX_COMPILER_ID:GNU>:-Wall>
    $<$<CXX_COMPILER_ID:GNU>:-Wextra>
    $<$<CXX_COMPILER_ID:GNU>:-Wpedantic>
    $<$<CXX_COMPILER_ID:GNU>:-Werror>
)

# Debug configuration
target_compile_options(orderbook PRIVATE
    $<$<AND:$<CONFIG:Debug>,$<CXX_COMPILER_ID:GNU>>:-O0>
    $<$<AND:$<CONFIG:Debug>,$<CXX_COMPILER_ID:GNU>>:-g>
)

# Release configuration
target_compile_options(orderbook PRIVATE
    $<$<AND:$<CONFIG:Release>,$<CXX_COMPILER_ID:GNU>>:-O3>
    $<$<AND:$<CONFIG:Release>,$<CXX_COMPILER_ID:GNU>>:-march=native>
)

# Exchange executable
add_executable(exchange
    src/main.cpp
)

# Link executable against order book library
target_link_libraries(exchange PRIVATE
    orderbook
)
