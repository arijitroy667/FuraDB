cmake_minimum_required(VERSION 3.20)

project(
    ArizDB
    VERSION 0.1.0
    DESCRIPTION "A database management system built from scratch"
    LANGUAGES CXX
)

# C++ Standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Main executable
add_executable(arizdb
    src/main.cpp
)

# Include directories
target_include_directories(arizdb
    PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

# Compiler warnings
target_compile_options(arizdb
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wshadow
)

# Testing
include(CTest)

if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()