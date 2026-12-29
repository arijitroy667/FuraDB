#pragma once

#include <cstddef>
#include <string>

namespace furadb {

enum class TokenType {
    // Keywords
    SELECT, INSERT, INTO, VALUES, DELETE, FROM, WHERE,
    CREATE, TABLE, INT, INTEGER, VARCHAR, AND, OR, NOT,

    // Identifiers and literals
    IDENTIFIER,
    INTEGER_LITERAL,
    STRING_LITERAL,

    // Operators
    EQUAL,
    NOT_EQUAL,
    LESS,
    LESS_EQUAL,
    GREATER,
    GREATER_EQUAL,

    // Punctuation
    STAR,
    COMMA,
    DOT,
    LEFT_PAREN,
    RIGHT_PAREN,
    SEMICOLON,

    END_OF_FILE
};

struct Token {
    TokenType type;
    std::string lexeme;
    std::size_t position{0};
};

const char* TokenTypeToString(TokenType type);

}