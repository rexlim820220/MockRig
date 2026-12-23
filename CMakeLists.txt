cmake_minimum_required(VERSION 3.15)
project(MockRig LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Header-only library (interface + mock implementations are all in headers)
add_library(mockrig INTERFACE)
target_include_directories(mockrig INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)

# --- Tests ---
add_executable(test_mocks tests/test_mocks.cpp)
target_link_libraries(test_mocks PRIVATE mockrig)

# --- Examples ---
add_executable(alignment_demo examples/alignment_demo.cpp)
target_link_libraries(alignment_demo PRIVATE mockrig)

# Windows: UTF-8 source files
if(MSVC)
    target_compile_options(test_mocks PRIVATE /utf-8)
    target_compile_options(alignment_demo PRIVATE /utf-8)
endif()

# CTest integration
enable_testing()
add_test(NAME test_mocks COMMAND test_mocks)
