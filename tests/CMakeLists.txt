add_executable(FuraDBBasicTest basic_test.cpp)
target_include_directories(FuraDBBasicTest PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../include"
)

add_test(NAME FuraDBBasicTest COMMAND FuraDBBasicTest)
add_subdirectory(parser)
add_subdirectory(recovery)
add_subdirectory(transaction)
add_subdirectory(concurrency)
add_subdirectory(optimizer)

add_subdirectory(replication)
