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

# Exchange core library
add_library(orderbook STATIC
    src/Order.cpp
    src/OrderBook.cpp
    src/Exchange.cpp
    src/MatchingWorker.cpp
    src/RequestQueue.cpp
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

# Link executable against exchange core library
target_link_libraries(exchange PRIVATE
    orderbook
)

# GoogleTest
include(FetchContent)

FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_MakeAvailable(googletest)

# Enable testing
enable_testing()

# Test executable
add_executable(orderbook_tests
    tests/OrderBookTests.cpp
)

# Link tests against exchange core library and GoogleTest
target_link_libraries(orderbook_tests PRIVATE
    orderbook
    GTest::gtest_main
)

# Register GoogleTest tests with CTest
include(GoogleTest)

gtest_discover_tests(orderbook_tests)

# Google Benchmark
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    googlebenchmark
    URL https://github.com/google/benchmark/archive/refs/tags/v1.9.4.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_MakeAvailable(googlebenchmark)

# Benchmark executable
add_executable(orderbook_benchmarks
    benchmarks/OrderBookBenchmarks.cpp
)

target_link_libraries(orderbook_benchmarks PRIVATE
    orderbook
    benchmark::benchmark
)
