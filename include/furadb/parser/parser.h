#pragma once

#include <memory>
#include <vector>

#include "furadb/parser/ast.h"
#include "furadb/parser/token.h"

namespace furadb {

class Parser {
public:
    explicit Parser(std::vector<Token> tokens);

    std::unique_ptr<Statement> Parse();

private:
    const Token& Peek(std::size_t offset = 0) const;

    const Token& Advance();

    bool Check(TokenType type) const;

    bool Match(TokenType type);

    const Token& Consume(
        TokenType type,
        const char* message
    );

    void ConsumeOptionalSemicolon();

    std::unique_ptr<Statement> ParseStatement();

    std::unique_ptr<SelectStatement> ParseSelect();

    std::unique_ptr<InsertStatement> ParseInsert();

    std::unique_ptr<DeleteStatement> ParseDelete();

    std::unique_ptr<CreateTableStatement> ParseCreateTable();

    std::vector<std::string> ParseIdentifierList();

    std::unique_ptr<Expression> ParseExpression();

    std::unique_ptr<Expression> ParseOr();

    std::unique_ptr<Expression> ParseAnd();

    std::unique_ptr<Expression> ParseNot();

    std::unique_ptr<Expression> ParseComparison();

    std::unique_ptr<Expression> ParsePrimary();

    std::unique_ptr<Expression> ParseValue();

    std::vector<Token> tokens_;

    std::size_t current_{0};
};

}