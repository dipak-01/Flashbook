cmake_minimum_required(VERSION 3.20)
project(FlashBook VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

add_compile_options(-Wall -Wextra -Wpedantic)

find_package(Threads REQUIRED)

# Core library
add_library(flashbook_core
    src/order_book.cpp
    src/matching_engine.cpp
    src/fast_matching_engine.cpp
)
target_include_directories(flashbook_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
target_link_libraries(flashbook_core PUBLIC Threads::Threads)

# Main executable
add_executable(flashbook_cli
    src/main.cpp
)
target_link_libraries(flashbook_cli PRIVATE flashbook_core)

# Benchmark executable
add_executable(flashbook_bench
    benchmarks/benchmark_main.cpp
)
target_link_libraries(flashbook_bench PRIVATE flashbook_core)

# Unit tests
enable_testing()
find_package(GTest REQUIRED)

add_executable(flashbook_tests
    tests/order_book_test.cpp
    tests/matching_engine_test.cpp
    tests/edge_cases_test.cpp
    tests/fast_engine_test.cpp
    tests/spsc_ring_buffer_test.cpp
)
target_link_libraries(flashbook_tests
    PRIVATE
        flashbook_core
        GTest::gtest
        GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(flashbook_tests)
