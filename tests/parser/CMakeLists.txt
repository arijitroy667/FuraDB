add_executable(parser_test
    parser_test.cpp
    ${PROJECT_SOURCE_DIR}/src/parser/token.cpp
    ${PROJECT_SOURCE_DIR}/src/parser/lexer.cpp
    ${PROJECT_SOURCE_DIR}/src/parser/parser.cpp
)

target_include_directories(parser_test
    PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

target_compile_options(parser_test
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wshadow
)

add_test(
    NAME parser_test
    COMMAND parser_test
)