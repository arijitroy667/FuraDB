cmake_minimum_required(VERSION 3.20)

project(
    FuraDB
    VERSION 0.1.0
    DESCRIPTION "A database management system built from scratch"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(furadb

    src/main.cpp

    src/storage/disk_manager.cpp
    src/storage/page.cpp

    src/buffer/lru_replacer.cpp
    src/buffer/buffer_pool_manager.cpp

    src/storage/slotted_page.cpp
    src/storage/table_heap.cpp

    src/index/b_plus_tree.cpp

    src/parser/token.cpp
    src/parser/lexer.cpp
    src/parser/parser.cpp

    src/catalog/catalog_manager.cpp
    src/optimizer/query_optimizer.cpp
    src/execution/execution_engine.cpp

    src/recovery/log_manager.cpp
    src/recovery/recovery_manager.cpp
    src/recovery/checkpoint_manager.cpp

    src/replication/replication_manager.cpp

    src/transaction/transaction_manager.cpp

    src/concurrency/lock_manager.cpp

    src/concurrency/mvcc_manager.cpp

)

target_include_directories(furadb
    PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

target_compile_options(furadb
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wshadow
)

include(CTest)

if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()

option(FURADB_BUILD_BENCHMARKS "Build FuraDB microbenchmarks" OFF)
if(FURADB_BUILD_BENCHMARKS)
    add_executable(furadb_benchmark benchmarks/furadb_benchmark.cpp
        src/storage/disk_manager.cpp
        src/recovery/log_manager.cpp
    )
    target_include_directories(furadb_benchmark PRIVATE ${PROJECT_SOURCE_DIR}/include)
    target_compile_options(furadb_benchmark PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()
