add_executable(
    log_manager_test
    log_manager_test.cpp
    ${PROJECT_SOURCE_DIR}/src/recovery/log_manager.cpp
)

target_include_directories(
    log_manager_test
    PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)

target_compile_options(
    log_manager_test
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(
    NAME log_manager_test
    COMMAND log_manager_test
)