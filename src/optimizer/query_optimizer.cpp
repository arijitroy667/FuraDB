#include "furadb/optimizer/query_plan.h"

#include <stdexcept>
#include <utility>

namespace furadb {
namespace {

using Predicate = std::function<bool(const Row&)>;

int Compare(const Value& lhs, const Value& rhs) {
    if (lhs.index() != rhs.index()) {
        throw std::runtime_error("Cannot compare different value types");
    }
    if (std::holds_alternative<int64_t>(lhs)) {
        const auto a = std::get<int64_t>(lhs);
        const auto b = std::get<int64_t>(rhs);
        return (a > b) - (a < b);
    }
    const auto& a = std::get<std::string>(lhs);
    const auto& b = std::get<std::string>(rhs);
    return (a > b) - (a < b);
}

bool ApplyComparison(int result, ComparisonOperator op) {
    switch (op) {
        case ComparisonOperator::EQUAL: return result == 0;
        case ComparisonOperator::NOT_EQUAL: return result != 0;
        case ComparisonOperator::LESS: return result < 0;
        case ComparisonOperator::LESS_EQUAL: return result <= 0;
        case ComparisonOperator::GREATER: return result > 0;
        case ComparisonOperator::GREATER_EQUAL: return result >= 0;
    }
    throw std::runtime_error("Unknown comparison operator");
}

struct CompiledValue {
    bool constant{false};
    Value value{int64_t{0}};
    std::size_t column_index{0};
    std::function<Value(const Row&)> evaluate;
};

CompiledValue CompileValue(const Expression* expression, const Schema& schema) {
    if (const auto* integer = dynamic_cast<const IntegerExpression*>(expression)) {
        CompiledValue result;
        result.constant = true;
        result.value = integer->value;
        result.evaluate = [value = result.value](const Row&) { return value; };
        return result;
    }
    if (const auto* string = dynamic_cast<const StringExpression*>(expression)) {
        CompiledValue result;
        result.constant = true;
        result.value = string->value;
        result.evaluate = [value = result.value](const Row&) { return value; };
        return result;
    }
    if (const auto* column = dynamic_cast<const ColumnExpression*>(expression)) {
        const int index = schema.GetColumnIndex(column->name);
        if (index < 0) {
            throw std::runtime_error("Unknown column: " + column->name);
        }
        CompiledValue result;
        result.column_index = static_cast<std::size_t>(index);
        result.evaluate = [column_index = result.column_index](const Row& row) -> Value {
            if (column_index >= row.size()) {
                throw std::runtime_error("Row does not match compiled query schema");
            }
            return row[column_index];
        };
        return result;
    }
    throw std::runtime_error("Unsupported value expression in WHERE clause");
}

struct CompiledPredicate {
    bool constant{false};
    bool value{true};
    Predicate evaluate;
};

CompiledPredicate CompilePredicate(const Expression* expression, const Schema& schema) {
    if (expression == nullptr) {
        return {true, true, [](const Row&) { return true; }};
    }
    if (const auto* comparison = dynamic_cast<const ComparisonExpression*>(expression)) {
        auto lhs = CompileValue(comparison->left.get(), schema);
        auto rhs = CompileValue(comparison->right.get(), schema);
        if (lhs.constant && rhs.constant) {
            const bool folded = ApplyComparison(Compare(lhs.value, rhs.value), comparison->op);
            return {true, folded, [folded](const Row&) { return folded; }};
        }
        const auto op = comparison->op;
        return {false, true,
                [lhs_eval = std::move(lhs.evaluate), rhs_eval = std::move(rhs.evaluate), op](const Row& row) {
                    return ApplyComparison(Compare(lhs_eval(row), rhs_eval(row)), op);
                }};
    }
    if (const auto* logical = dynamic_cast<const LogicalExpression*>(expression)) {
        auto lhs = CompilePredicate(logical->left.get(), schema);
        auto rhs = CompilePredicate(logical->right.get(), schema);
        if (logical->op == LogicalOperator::AND) {
            if (lhs.constant && !lhs.value) return {true, false, [](const Row&) { return false; }};
            if (rhs.constant && !rhs.value) return {true, false, [](const Row&) { return false; }};
            if (lhs.constant && lhs.value) return rhs;
            if (rhs.constant && rhs.value) return lhs;
            return {false, true,
                    [left = std::move(lhs.evaluate), right = std::move(rhs.evaluate)](const Row& row) {
                        return left(row) && right(row);
                    }};
        }
        if (lhs.constant && lhs.value) return {true, true, [](const Row&) { return true; }};
        if (rhs.constant && rhs.value) return {true, true, [](const Row&) { return true; }};
        if (lhs.constant && !lhs.value) return rhs;
        if (rhs.constant && !rhs.value) return lhs;
        return {false, true,
                [left = std::move(lhs.evaluate), right = std::move(rhs.evaluate)](const Row& row) {
                    return left(row) || right(row);
                }};
    }
    if (const auto* negation = dynamic_cast<const NotExpression*>(expression)) {
        auto child = CompilePredicate(negation->expression.get(), schema);
        if (child.constant) {
            const bool folded = !child.value;
            return {true, folded, [folded](const Row&) { return folded; }};
        }
        return {false, true, [predicate = std::move(child.evaluate)](const Row& row) {
            return !predicate(row);
        }};
    }
    throw std::runtime_error("Invalid WHERE expression");
}

} // namespace

SelectPlan QueryOptimizer::OptimizeSelect(const SelectStatement& statement,
                                          const Schema& schema) const {
    SelectPlan plan;
    if (statement.select_all) {
        for (std::size_t i = 0; i < schema.GetColumnCount(); ++i) {
            plan.projection.push_back(i);
            plan.output_columns.push_back(schema.GetColumns()[i].name);
        }
    } else {
        for (const auto& name : statement.columns) {
            const int index = schema.GetColumnIndex(name);
            if (index < 0) throw std::runtime_error("Unknown column: " + name);
            plan.projection.push_back(static_cast<std::size_t>(index));
            plan.output_columns.push_back(name);
        }
    }

    auto predicate = CompilePredicate(statement.where.get(), schema);
    plan.predicate = std::move(predicate.evaluate);
    plan.predicate_is_constant = predicate.constant;
    plan.constant_predicate_value = predicate.value;

    plan.explanation = "TABLE SCAN; FILTER: ";
    if (plan.predicate_is_constant) {
        plan.explanation += plan.constant_predicate_value ? "TRUE (constant-folded)" : "FALSE (constant-folded)";
    } else {
        plan.explanation += "compiled predicate (column references resolved)";
    }
    plan.explanation += "; PROJECTION: ";
    for (std::size_t i = 0; i < plan.output_columns.size(); ++i) {
        if (i != 0) plan.explanation += ", ";
        plan.explanation += plan.output_columns[i];
    }
    return plan;
}

} // namespace furadb
