#include "furadb/parser/lexer.h"

#include <cctype>
#include <stdexcept>
#include <unordered_map>
#include <utility>

namespace furadb {

namespace {

std::string Uppercase(std::string value) {
    for (char& ch : value) {
        ch = static_cast<char>(
            std::toupper(static_cast<unsigned char>(ch))
        );
    }

    return value;
}

const std::unordered_map<std::string, TokenType> KEYWORDS = {
    {"SELECT", TokenType::SELECT},
    {"INSERT", TokenType::INSERT},
    {"INTO", TokenType::INTO},
    {"VALUES", TokenType::VALUES},
    {"DELETE", TokenType::DELETE},
    {"FROM", TokenType::FROM},
    {"WHERE", TokenType::WHERE},
    {"CREATE", TokenType::CREATE},
    {"TABLE", TokenType::TABLE},
    {"INT", TokenType::INT},
    {"INTEGER", TokenType::INTEGER},
    {"VARCHAR", TokenType::VARCHAR},
    {"AND", TokenType::AND},
    {"OR", TokenType::OR},
    {"NOT", TokenType::NOT}
};

}

Lexer::Lexer(std::string input)
    : input_(std::move(input)) {}

char Lexer::Peek(std::size_t offset) const {
    std::size_t index = current_ + offset;

    if (index >= input_.size()) {
        return '\0';
    }

    return input_[index];
}

char Lexer::Advance() {
    if (current_ >= input_.size()) {
        return '\0';
    }

    return input_[current_++];
}

bool Lexer::Match(char expected) {
    if (Peek() != expected) {
        return false;
    }

    ++current_;
    return true;
}

void Lexer::SkipWhitespace() {
    while (std::isspace(
        static_cast<unsigned char>(Peek())
    )) {
        ++current_;
    }
}

Token Lexer::MakeToken(
    TokenType type,
    std::size_t start,
    std::size_t length
) const {
    return Token{
        type,
        input_.substr(start, length),
        start
    };
}

Token Lexer::ReadWordOrKeyword() {
    std::size_t start = current_;

    while (
        std::isalnum(static_cast<unsigned char>(Peek())) ||
        Peek() == '_'
    ) {
        ++current_;
    }

    std::string word = input_.substr(
        start,
        current_ - start
    );

    auto it = KEYWORDS.find(Uppercase(word));

    if (it != KEYWORDS.end()) {
        return Token{it->second, word, start};
    }

    return Token{
        TokenType::IDENTIFIER,
        word,
        start
    };
}

Token Lexer::ReadNumber() {
    std::size_t start = current_;

    while (std::isdigit(
        static_cast<unsigned char>(Peek())
    )) {
        ++current_;
    }

    return MakeToken(
        TokenType::INTEGER_LITERAL,
        start,
        current_ - start
    );
}

Token Lexer::ReadString() {
    std::size_t start = current_;

    Advance(); // Opening quote

    std::string value;

    while (Peek() != '\0') {
        if (Peek() == '\'') {
            Advance();

            // SQL escaping: 'it''s'
            if (Peek() == '\'') {
                Advance();
                value.push_back('\'');
                continue;
            }

            return Token{
                TokenType::STRING_LITERAL,
                value,
                start
            };
        }

        value.push_back(Advance());
    }

    throw std::runtime_error(
        "Lexer error: unterminated string literal at position " +
        std::to_string(start)
    );
}

std::vector<Token> Lexer::Tokenize() {
    std::vector<Token> tokens;

    while (true) {
        SkipWhitespace();

        std::size_t start = current_;
        char ch = Peek();

        if (ch == '\0') {
            tokens.push_back({
                TokenType::END_OF_FILE,
                "",
                current_
            });

            break;
        }

        if (
            std::isalpha(static_cast<unsigned char>(ch)) ||
            ch == '_'
        ) {
            tokens.push_back(ReadWordOrKeyword());
            continue;
        }

        if (std::isdigit(
            static_cast<unsigned char>(ch)
        )) {
            tokens.push_back(ReadNumber());
            continue;
        }

        if (ch == '\'') {
            tokens.push_back(ReadString());
            continue;
        }

        Advance();

        switch (ch) {
            case '=':
                tokens.push_back(
                    MakeToken(TokenType::EQUAL, start, 1)
                );
                break;

            case '!':
                if (Match('=')) {
                    tokens.push_back(
                        MakeToken(TokenType::NOT_EQUAL, start, 2)
                    );
                } else {
                    throw std::runtime_error(
                        "Expected '=' after '!'"
                    );
                }
                break;

            case '<':
                if (Match('=')) {
                    tokens.push_back(
                        MakeToken(TokenType::LESS_EQUAL, start, 2)
                    );
                } else if (Match('>')) {
                    tokens.push_back(
                        MakeToken(TokenType::NOT_EQUAL, start, 2)
                    );
                } else {
                    tokens.push_back(
                        MakeToken(TokenType::LESS, start, 1)
                    );
                }
                break;

            case '>':
                if (Match('=')) {
                    tokens.push_back(
                        MakeToken(TokenType::GREATER_EQUAL, start, 2)
                    );
                } else {
                    tokens.push_back(
                        MakeToken(TokenType::GREATER, start, 1)
                    );
                }
                break;

            case '*':
                tokens.push_back(
                    MakeToken(TokenType::STAR, start, 1)
                );
                break;

            case ',':
                tokens.push_back(
                    MakeToken(TokenType::COMMA, start, 1)
                );
                break;

            case '.':
                tokens.push_back(
                    MakeToken(TokenType::DOT, start, 1)
                );
                break;

            case '(':
                tokens.push_back(
                    MakeToken(TokenType::LEFT_PAREN, start, 1)
                );
                break;

            case ')':
                tokens.push_back(
                    MakeToken(TokenType::RIGHT_PAREN, start, 1)
                );
                break;

            case ';':
                tokens.push_back(
                    MakeToken(TokenType::SEMICOLON, start, 1)
                );
                break;

            default:
                throw std::runtime_error(
                    "Unexpected character at position " +
                    std::to_string(start)
                );
        }
    }

    return tokens;
}

}