add_executable(optimizer_test
    optimizer_test.cpp
    ${PROJECT_SOURCE_DIR}/src/optimizer/query_optimizer.cpp
    ${PROJECT_SOURCE_DIR}/src/parser/token.cpp
    ${PROJECT_SOURCE_DIR}/src/parser/lexer.cpp
    ${PROJECT_SOURCE_DIR}/src/parser/parser.cpp
)

target_include_directories(optimizer_test PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_compile_options(optimizer_test PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
add_test(NAME optimizer_test COMMAND optimizer_test)
