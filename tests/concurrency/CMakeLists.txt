add_executable(
    mvcc_test
    mvcc_test.cpp
    ${PROJECT_SOURCE_DIR}/src/concurrency/mvcc_manager.cpp
)

target_include_directories(
    mvcc_test
    PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)

add_test(
    NAME mvcc_test
    COMMAND mvcc_test
)