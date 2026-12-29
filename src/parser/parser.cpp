#include "furadb/parser/parser.h"

#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

namespace furadb {

Parser::Parser(std::vector<Token> tokens)
    : tokens_(std::move(tokens)) {

    if (
        tokens_.empty() ||
        tokens_.back().type != TokenType::END_OF_FILE
    ) {
        tokens_.push_back({
            TokenType::END_OF_FILE,
            "",
            0
        });
    }
}

const Token& Parser::Peek(std::size_t offset) const {
    std::size_t index = current_ + offset;

    if (index >= tokens_.size()) {
        return tokens_.back();
    }

    return tokens_[index];
}

const Token& Parser::Advance() {
    if (!Check(TokenType::END_OF_FILE)) {
        ++current_;
    }

    return tokens_[current_ - 1];
}

bool Parser::Check(TokenType type) const {
    return Peek().type == type;
}

bool Parser::Match(TokenType type) {
    if (!Check(type)) {
        return false;
    }

    Advance();
    return true;
}

const Token& Parser::Consume(
    TokenType type,
    const char* message
) {
    if (Check(type)) {
        return Advance();
    }

    throw std::runtime_error(
        "Parser error at position " +
        std::to_string(Peek().position) +
        ": " + message +
        " (found " +
        TokenTypeToString(Peek().type) + ")"
    );
}

void Parser::ConsumeOptionalSemicolon() {
    Match(TokenType::SEMICOLON);

    Consume(
        TokenType::END_OF_FILE,
        "unexpected token after statement"
    );
}

std::unique_ptr<Statement> Parser::Parse() {
    auto statement = ParseStatement();

    ConsumeOptionalSemicolon();

    return statement;
}

std::unique_ptr<Statement> Parser::ParseStatement() {
    if (Match(TokenType::SELECT)) {
        return ParseSelect();
    }

    if (Match(TokenType::INSERT)) {
        return ParseInsert();
    }

    if (Match(TokenType::DELETE)) {
        return ParseDelete();
    }

    if (Match(TokenType::CREATE)) {
        return ParseCreateTable();
    }

    throw std::runtime_error(
        "Parser error: expected SELECT, INSERT, DELETE, or CREATE"
    );
}

// ---------------- SELECT ----------------

std::vector<std::string> Parser::ParseIdentifierList() {
    std::vector<std::string> names;

    names.push_back(
        Consume(
            TokenType::IDENTIFIER,
            "expected column name"
        ).lexeme
    );

    while (Match(TokenType::COMMA)) {
        names.push_back(
            Consume(
                TokenType::IDENTIFIER,
                "expected column name after comma"
            ).lexeme
        );
    }

    return names;
}

std::unique_ptr<SelectStatement> Parser::ParseSelect() {
    auto stmt = std::make_unique<SelectStatement>();

    if (Match(TokenType::STAR)) {
        stmt->select_all = true;
    } else {
        stmt->columns = ParseIdentifierList();
    }

    Consume(
        TokenType::FROM,
        "expected FROM after selected columns"
    );

    stmt->table_name = Consume(
        TokenType::IDENTIFIER,
        "expected table name"
    ).lexeme;

    if (Match(TokenType::WHERE)) {
        stmt->where = ParseExpression();
    }

    return stmt;
}

// ---------------- INSERT ----------------

std::unique_ptr<InsertStatement> Parser::ParseInsert() {
    auto stmt = std::make_unique<InsertStatement>();

    Consume(
        TokenType::INTO,
        "expected INTO after INSERT"
    );

    stmt->table_name = Consume(
        TokenType::IDENTIFIER,
        "expected table name"
    ).lexeme;

    Consume(
        TokenType::VALUES,
        "expected VALUES"
    );

    Consume(
        TokenType::LEFT_PAREN,
        "expected '(' before values"
    );

    stmt->values.push_back(ParseValue());

    while (Match(TokenType::COMMA)) {
        stmt->values.push_back(ParseValue());
    }

    Consume(
        TokenType::RIGHT_PAREN,
        "expected ')' after values"
    );

    return stmt;
}

// ---------------- DELETE ----------------

std::unique_ptr<DeleteStatement> Parser::ParseDelete() {
    auto stmt = std::make_unique<DeleteStatement>();

    Consume(
        TokenType::FROM,
        "expected FROM after DELETE"
    );

    stmt->table_name = Consume(
        TokenType::IDENTIFIER,
        "expected table name"
    ).lexeme;

    if (Match(TokenType::WHERE)) {
        stmt->where = ParseExpression();
    }

    return stmt;
}

// ---------------- CREATE TABLE ----------------

std::unique_ptr<CreateTableStatement>
Parser::ParseCreateTable() {

    auto stmt = std::make_unique<CreateTableStatement>();

    Consume(
        TokenType::TABLE,
        "expected TABLE after CREATE"
    );

    stmt->table_name = Consume(
        TokenType::IDENTIFIER,
        "expected table name"
    ).lexeme;

    Consume(
        TokenType::LEFT_PAREN,
        "expected '(' before column definitions"
    );

    do {
        ColumnDefinition column;

        column.name = Consume(
            TokenType::IDENTIFIER,
            "expected column name"
        ).lexeme;

        if (
            Match(TokenType::INT) ||
            Match(TokenType::INTEGER)
        ) {
            column.type = ColumnType::INTEGER;
        } else if (Match(TokenType::VARCHAR)) {

            column.type = ColumnType::VARCHAR;

            Consume(
                TokenType::LEFT_PAREN,
                "expected '(' after VARCHAR"
            );

            const Token& length = Consume(
                TokenType::INTEGER_LITERAL,
                "expected VARCHAR length"
            );

            try {
                unsigned long parsed = std::stoul(length.lexeme);

                if (
                    parsed == 0 ||
                    parsed > std::numeric_limits<std::uint32_t>::max()
                ) {
                    throw std::out_of_range("VARCHAR length");
                }

                column.varchar_length =
                    static_cast<std::uint32_t>(parsed);

            } catch (const std::exception&) {
                throw std::runtime_error(
                    "Invalid VARCHAR length"
                );
            }

            Consume(
                TokenType::RIGHT_PAREN,
                "expected ')' after VARCHAR length"
            );

        } else {
            throw std::runtime_error(
                "Expected INT, INTEGER, or VARCHAR"
            );
        }

        stmt->columns.push_back(std::move(column));

    } while (Match(TokenType::COMMA));

    Consume(
        TokenType::RIGHT_PAREN,
        "expected ')' after column definitions"
    );

    return stmt;
}

// ---------------- EXPRESSIONS ----------------

std::unique_ptr<Expression> Parser::ParseExpression() {
    return ParseOr();
}

std::unique_ptr<Expression> Parser::ParseOr() {
    auto expr = ParseAnd();

    while (Match(TokenType::OR)) {
        auto right = ParseAnd();

        expr = std::make_unique<LogicalExpression>(
            std::move(expr),
            LogicalOperator::OR,
            std::move(right)
        );
    }

    return expr;
}

std::unique_ptr<Expression> Parser::ParseAnd() {
    auto expr = ParseNot();

    while (Match(TokenType::AND)) {
        auto right = ParseNot();

        expr = std::make_unique<LogicalExpression>(
            std::move(expr),
            LogicalOperator::AND,
            std::move(right)
        );
    }

    return expr;
}

std::unique_ptr<Expression> Parser::ParseNot() {
    if (Match(TokenType::NOT)) {
        return std::make_unique<NotExpression>(
            ParseNot()
        );
    }

    return ParseComparison();
}

std::unique_ptr<Expression> Parser::ParseComparison() {
    auto left = ParsePrimary();

    ComparisonOperator op;
    bool has_operator = true;

    if (Match(TokenType::EQUAL)) {
        op = ComparisonOperator::EQUAL;
    } else if (Match(TokenType::NOT_EQUAL)) {
        op = ComparisonOperator::NOT_EQUAL;
    } else if (Match(TokenType::LESS)) {
        op = ComparisonOperator::LESS;
    } else if (Match(TokenType::LESS_EQUAL)) {
        op = ComparisonOperator::LESS_EQUAL;
    } else if (Match(TokenType::GREATER)) {
        op = ComparisonOperator::GREATER;
    } else if (Match(TokenType::GREATER_EQUAL)) {
        op = ComparisonOperator::GREATER_EQUAL;
    } else {
        has_operator = false;
    }

    if (!has_operator) {
        return left;
    }

    auto right = ParsePrimary();

    return std::make_unique<ComparisonExpression>(
        std::move(left),
        op,
        std::move(right)
    );
}

std::unique_ptr<Expression> Parser::ParsePrimary() {
    if (Match(TokenType::LEFT_PAREN)) {
        auto expr = ParseExpression();

        Consume(
            TokenType::RIGHT_PAREN,
            "expected ')' after expression"
        );

        return expr;
    }

    if (Check(TokenType::IDENTIFIER)) {
        return std::make_unique<ColumnExpression>(
            Advance().lexeme
        );
    }

    if (
        Check(TokenType::INTEGER_LITERAL) ||
        Check(TokenType::STRING_LITERAL)
    ) {
        return ParseValue();
    }

    throw std::runtime_error(
        "Expected column name, literal, or parenthesized expression"
    );
}

std::unique_ptr<Expression> Parser::ParseValue() {
    if (Match(TokenType::INTEGER_LITERAL)) {
        const Token& token = tokens_[current_ - 1];

        try {
            return std::make_unique<IntegerExpression>(
                std::stoll(token.lexeme)
            );
        } catch (const std::exception&) {
            throw std::runtime_error(
                "Integer literal is outside supported range"
            );
        }
    }

    if (Match(TokenType::STRING_LITERAL)) {
        return std::make_unique<StringExpression>(
            tokens_[current_ - 1].lexeme
        );
    }

    throw std::runtime_error(
        "Expected integer or string value"
    );
}

}