add_executable(
    lock_manager_test
    lock_manager_test.cpp
    ${PROJECT_SOURCE_DIR}/src/concurrency/lock_manager.cpp
    ${PROJECT_SOURCE_DIR}/src/transaction/transaction_manager.cpp
    ${PROJECT_SOURCE_DIR}/src/recovery/log_manager.cpp
)

target_include_directories(
    lock_manager_test
    PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)

add_test(
    NAME lock_manager_test
    COMMAND lock_manager_test
)