add_executable(
    transaction_manager_test
    transaction_manager_test.cpp
    ${PROJECT_SOURCE_DIR}/src/transaction/transaction_manager.cpp
    ${PROJECT_SOURCE_DIR}/src/recovery/log_manager.cpp
    ${PROJECT_SOURCE_DIR}/src/concurrency/lock_manager.cpp
)

target_include_directories(
    transaction_manager_test
    PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)

target_compile_options(
    transaction_manager_test
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(
    NAME transaction_manager_test
    COMMAND transaction_manager_test
)