add_executable(
    replication_test
    replication_test.cpp
    "${PROJECT_SOURCE_DIR}/src/recovery/log_manager.cpp"
    "${PROJECT_SOURCE_DIR}/src/replication/replication_manager.cpp"
)
target_include_directories(replication_test PRIVATE "${PROJECT_SOURCE_DIR}/include")
add_test(NAME replication_test COMMAND replication_test)
