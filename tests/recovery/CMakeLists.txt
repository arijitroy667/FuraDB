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
add_executable(
    recovery_test
    recovery_test.cpp
    ${PROJECT_SOURCE_DIR}/src/recovery/log_manager.cpp
    ${PROJECT_SOURCE_DIR}/src/recovery/recovery_manager.cpp
    ${PROJECT_SOURCE_DIR}/src/recovery/checkpoint_manager.cpp
    ${PROJECT_SOURCE_DIR}/src/storage/disk_manager.cpp
)

target_include_directories(recovery_test PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_compile_options(recovery_test PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
add_test(NAME recovery_test COMMAND recovery_test)
