add_executable(b_plus_tree_test
    b_plus_tree_test.cpp
    ${PROJECT_SOURCE_DIR}/src/storage/disk_manager.cpp
    ${PROJECT_SOURCE_DIR}/src/storage/page.cpp
    ${PROJECT_SOURCE_DIR}/src/buffer/lru_replacer.cpp
    ${PROJECT_SOURCE_DIR}/src/buffer/buffer_pool_manager.cpp
    ${PROJECT_SOURCE_DIR}/src/index/b_plus_tree.cpp
)

target_include_directories(b_plus_tree_test PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_compile_options(b_plus_tree_test PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME b_plus_tree_test COMMAND b_plus_tree_test)
