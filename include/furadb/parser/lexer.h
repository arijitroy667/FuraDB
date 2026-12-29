#pragma once

#include <string>
#include <vector>

#include "furadb/parser/token.h"

namespace furadb {

class Lexer {
public:
    explicit Lexer(std::string input);

    std::vector<Token> Tokenize();

private:
    char Peek(std::size_t offset = 0) const;
    char Advance();
    bool Match(char expected);

    void SkipWhitespace();

    Token ReadWordOrKeyword();
    Token ReadNumber();
    Token ReadString();

    Token MakeToken(
        TokenType type,
        std::size_t start,
        std::size_t length
    ) const;

    std::string input_;
    std::size_t current_{0};
};

}