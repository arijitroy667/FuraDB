#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace furadb {

enum class StatementType {
    SELECT,
    INSERT,
    DELETE,
    CREATE_TABLE
};

enum class ColumnType {
    INTEGER,
    VARCHAR
};

enum class ComparisonOperator {
    EQUAL,
    NOT_EQUAL,
    LESS,
    LESS_EQUAL,
    GREATER,
    GREATER_EQUAL
};

enum class LogicalOperator {
    AND,
    OR
};

// ---------------- EXPRESSIONS ----------------

struct Expression {
    virtual ~Expression() = default;
};

struct ColumnExpression final : Expression {
    explicit ColumnExpression(std::string column_name)
        : name(std::move(column_name)) {}

    std::string name;
};

struct IntegerExpression final : Expression {
    explicit IntegerExpression(std::int64_t integer_value)
        : value(integer_value) {}

    std::int64_t value;
};

struct StringExpression final : Expression {
    explicit StringExpression(std::string string_value)
        : value(std::move(string_value)) {}

    std::string value;
};

struct ComparisonExpression final : Expression {
    ComparisonExpression(
        std::unique_ptr<Expression> lhs,
        ComparisonOperator comparison_operator,
        std::unique_ptr<Expression> rhs
    )
        : left(std::move(lhs)),
          op(comparison_operator),
          right(std::move(rhs)) {}

    std::unique_ptr<Expression> left;
    ComparisonOperator op;
    std::unique_ptr<Expression> right;
};

struct LogicalExpression final : Expression {
    LogicalExpression(
        std::unique_ptr<Expression> lhs,
        LogicalOperator logical_operator,
        std::unique_ptr<Expression> rhs
    )
        : left(std::move(lhs)),
          op(logical_operator),
          right(std::move(rhs)) {}

    std::unique_ptr<Expression> left;
    LogicalOperator op;
    std::unique_ptr<Expression> right;
};

struct NotExpression final : Expression {
    explicit NotExpression(std::unique_ptr<Expression> expr)
        : expression(std::move(expr)) {}

    std::unique_ptr<Expression> expression;
};

// ---------------- STATEMENTS ----------------

struct Statement {
    explicit Statement(StatementType statement_type)
        : type(statement_type) {}

    virtual ~Statement() = default;

    StatementType type;
};

struct SelectStatement final : Statement {
    SelectStatement()
        : Statement(StatementType::SELECT) {}

    bool select_all{false};
    std::vector<std::string> columns;
    std::string table_name;
    std::unique_ptr<Expression> where;
};

struct InsertStatement final : Statement {
    InsertStatement()
        : Statement(StatementType::INSERT) {}

    std::string table_name;
    std::vector<std::unique_ptr<Expression>> values;
};

struct DeleteStatement final : Statement {
    DeleteStatement()
        : Statement(StatementType::DELETE) {}

    std::string table_name;
    std::unique_ptr<Expression> where;
};

struct ColumnDefinition {
    std::string name;
    ColumnType type{ColumnType::INTEGER};
    std::uint32_t varchar_length{0};
};

struct CreateTableStatement final : Statement {
    CreateTableStatement()
        : Statement(StatementType::CREATE_TABLE) {}

    std::string table_name;
    std::vector<ColumnDefinition> columns;
};

} // namespace furadb