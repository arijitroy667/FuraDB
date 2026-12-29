#include "furadb/execution/execution_engine.h"

#include <cstring>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace furadb {

namespace {

void WriteUint32(
    std::vector<char>& buffer,
    uint32_t value
) {
    const char* ptr = reinterpret_cast<const char*>(&value);

    buffer.insert(buffer.end(), ptr, ptr + sizeof(value));
}

uint32_t ReadUint32(
    const std::vector<char>& buffer,
    std::size_t& offset
) {

    if (offset + sizeof(uint32_t) > buffer.size()) {
        throw std::runtime_error("Corrupt record");
    }

    uint32_t value;

    std::memcpy(
        &value,
        buffer.data() + offset,
        sizeof(value)
    );

    offset += sizeof(value);

    return value;
}

std::vector<char> Serialize(
    const Row& row
) {

    std::vector<char> buffer;

    WriteUint32(
        buffer,
        static_cast<uint32_t>(row.size())
    );

    for (const Value& value : row) {

        if (std::holds_alternative<int64_t>(value)) {

            buffer.push_back(0);

            int64_t integer = std::get<int64_t>(value);

            const char* ptr =
                reinterpret_cast<const char*>(&integer);

            buffer.insert(
                buffer.end(),
                ptr,
                ptr + sizeof(integer)
            );
        }
        else {

            buffer.push_back(1);

            const std::string& str =
                std::get<std::string>(value);

            WriteUint32(
                buffer,
                static_cast<uint32_t>(str.size())
            );

            buffer.insert(
                buffer.end(),
                str.begin(),
                str.end()
            );
        }
    }

    return buffer;
}

Row Deserialize(
    const std::vector<char>& buffer
) {

    std::size_t offset = 0;

    uint32_t count = ReadUint32(buffer, offset);

    Row row;

    for (uint32_t i = 0; i < count; ++i) {

        if (offset >= buffer.size()) {
            throw std::runtime_error("Corrupt record");
        }

        char type = buffer[offset++];

        if (type == 0) {

            if (offset + sizeof(int64_t) > buffer.size()) {
                throw std::runtime_error("Corrupt integer value");
            }

            int64_t value;

            std::memcpy(
                &value,
                buffer.data() + offset,
                sizeof(value)
            );

            offset += sizeof(value);

            row.emplace_back(value);
        }
        else if (type == 1) {

            uint32_t length = ReadUint32(buffer, offset);

            if (offset + length > buffer.size()) {
                throw std::runtime_error("Corrupt string value");
            }

            row.emplace_back(
                std::string(
                    buffer.data() + offset,
                    length
                )
            );

            offset += length;
        }
        else {
            throw std::runtime_error("Unknown value type");
        }
    }

    if (offset != buffer.size()) {
        throw std::runtime_error("Unexpected trailing record bytes");
    }

    return row;
}

Value EvaluateValue(
    Expression* expression,
    const Schema& schema,
    const Row& row
) {

    if (auto* integer =
        dynamic_cast<IntegerExpression*>(expression)) {

        return integer->value;
    }

    if (auto* string =
        dynamic_cast<StringExpression*>(expression)) {

        return string->value;
    }

    if (auto* column =
        dynamic_cast<ColumnExpression*>(expression)) {

        int index = schema.GetColumnIndex(column->name);

        if (index < 0 ||
            static_cast<std::size_t>(index) >= row.size()) {

            throw std::runtime_error(
                "Unknown column: " + column->name
            );
        }

        return row[static_cast<std::size_t>(index)];
    }

    throw std::runtime_error(
        "Unsupported expression"
    );
}

bool CompareValues(
    const Value& left,
    const Value& right,
    ComparisonOperator op
) {

    if (left.index() != right.index()) {
        throw std::runtime_error(
            "Cannot compare different value types"
        );
    }

    int comparison = 0;

    if (std::holds_alternative<int64_t>(left)) {

        int64_t a = std::get<int64_t>(left);
        int64_t b = std::get<int64_t>(right);

        comparison = (a > b) - (a < b);
    }
    else {

        const std::string& a = std::get<std::string>(left);
        const std::string& b = std::get<std::string>(right);

        comparison = (a > b) - (a < b);
    }

    switch (op) {

        case ComparisonOperator::EQUAL:
            return comparison == 0;

        case ComparisonOperator::NOT_EQUAL:
            return comparison != 0;

        case ComparisonOperator::LESS:
            return comparison < 0;

        case ComparisonOperator::LESS_EQUAL:
            return comparison <= 0;

        case ComparisonOperator::GREATER:
            return comparison > 0;

        case ComparisonOperator::GREATER_EQUAL:
            return comparison >= 0;
    }

    return false;
}

bool EvaluateCondition(
    Expression* expression,
    const Schema& schema,
    const Row& row
) {

    if (expression == nullptr) {
        return true;
    }

    if (auto* comparison =
        dynamic_cast<ComparisonExpression*>(expression)) {

        Value left = EvaluateValue(
            comparison->left.get(),
            schema,
            row
        );

        Value right = EvaluateValue(
            comparison->right.get(),
            schema,
            row
        );

        return CompareValues(
            left,
            right,
            comparison->op
        );
    }

    if (auto* logical =
        dynamic_cast<LogicalExpression*>(expression)) {

        if (logical->op == LogicalOperator::AND) {

            return EvaluateCondition(
                logical->left.get(),
                schema,
                row
            ) && EvaluateCondition(
                logical->right.get(),
                schema,
                row
            );
        }

        return EvaluateCondition(
            logical->left.get(),
            schema,
            row
        ) || EvaluateCondition(
            logical->right.get(),
            schema,
            row
        );
    }

    if (auto* negation =
        dynamic_cast<NotExpression*>(expression)) {

        return !EvaluateCondition(
            negation->expression.get(),
            schema,
            row
        );
    }

    throw std::runtime_error(
        "Invalid WHERE expression"
    );
}

void ValidateValue(
    const Value& value,
    const Column& column
) {

    if (column.type == TypeId::INT32 ||
        column.type == TypeId::INT64) {

        if (!std::holds_alternative<int64_t>(value)) {
            throw std::runtime_error(
                "Expected integer for column " + column.name
            );
        }

        int64_t number = std::get<int64_t>(value);

        if (column.type == TypeId::INT32 &&
            (number < INT32_MIN || number > INT32_MAX)) {

            throw std::runtime_error(
                "Integer out of INT32 range: " + column.name
            );
        }
    }
    else if (column.type == TypeId::VARCHAR) {

        if (!std::holds_alternative<std::string>(value)) {
            throw std::runtime_error(
                "Expected string for column " + column.name
            );
        }

        if (std::get<std::string>(value).size() > column.length) {
            throw std::runtime_error(
                "VARCHAR length exceeded: " + column.name
            );
        }
    }
}

} // namespace

ExecutionEngine::ExecutionEngine(
    CatalogManager* catalog
)
    : catalog_(catalog) {

    if (catalog_ == nullptr) {
        throw std::invalid_argument(
            "Catalog manager cannot be null"
        );
    }
}

ExecutionResult ExecutionEngine::Execute(
    Statement* statement
) {

    if (statement == nullptr) {
        return ExecutionResult::Error(
            "Statement cannot be null"
        );
    }

    try {

        switch (statement->type) {

            case StatementType::CREATE_TABLE:
                return ExecuteCreateTable(
                    static_cast<CreateTableStatement*>(statement)
                );

            case StatementType::INSERT:
                return ExecuteInsert(
                    static_cast<InsertStatement*>(statement)
                );

            case StatementType::SELECT:
                return ExecuteSelect(
                    static_cast<SelectStatement*>(statement)
                );

            case StatementType::DELETE:
                return ExecuteDelete(
                    static_cast<DeleteStatement*>(statement)
                );
        }

        return ExecutionResult::Error(
            "Unsupported statement"
        );

    }
    catch (const std::exception& e) {

        return ExecutionResult::Error(e.what());
    }
}

ExecutionResult ExecutionEngine::ExecuteCreateTable(
    CreateTableStatement* statement
) {

    std::vector<Column> columns;

    for (const auto& definition : statement->columns) {

        Column column;

        column.name = definition.name;

        if (definition.type == ColumnType::INTEGER) {
            column.type = TypeId::INT32;
        }
        else {
            column.type = TypeId::VARCHAR;
            column.length = definition.varchar_length;
        }

        columns.push_back(std::move(column));
    }

    auto* table = catalog_->CreateTable(
        statement->table_name,
        Schema(std::move(columns))
    );

    if (table == nullptr) {
        return ExecutionResult::Error(
            "Table already exists: " + statement->table_name
        );
    }

    return ExecutionResult::Success(
        "Table created: " + statement->table_name
    );
}

ExecutionResult ExecutionEngine::ExecuteInsert(
    InsertStatement* statement
) {

    TableInfo* table = catalog_->GetTable(
        statement->table_name
    );

    if (table == nullptr) {
        return ExecutionResult::Error(
            "Table does not exist: " + statement->table_name
        );
    }

    const auto& columns = table->schema.GetColumns();

    if (statement->values.size() != columns.size()) {
        return ExecutionResult::Error(
            "INSERT value count does not match column count"
        );
    }

    Row row;

    for (std::size_t i = 0; i < columns.size(); ++i) {

        Value value = EvaluateValue(
            statement->values[i].get(),
            table->schema,
            row
        );

        ValidateValue(value, columns[i]);

        row.push_back(std::move(value));
    }

    auto bytes = Serialize(row);

    table->heap->InsertRecord(bytes);

    auto result = ExecutionResult::Success(
        "1 row inserted"
    );

    result.affected_rows = 1;

    return result;
}

ExecutionResult ExecutionEngine::ExecuteSelect(
    SelectStatement* statement
) {

    TableInfo* table = catalog_->GetTable(
        statement->table_name
    );

    if (table == nullptr) {
        return ExecutionResult::Error(
            "Table does not exist: " + statement->table_name
        );
    }

    const auto& schema = table->schema;

    std::vector<std::size_t> projection;

    ExecutionResult result = ExecutionResult::Success();

    if (statement->select_all) {

        for (std::size_t i = 0;
             i < schema.GetColumnCount(); ++i) {

            projection.push_back(i);

            result.columns.push_back(
                schema.GetColumns()[i].name
            );
        }
    }
    else {

        for (const auto& name : statement->columns) {

            int index = schema.GetColumnIndex(name);

            if (index < 0) {
                return ExecutionResult::Error(
                    "Unknown column: " + name
                );
            }

            projection.push_back(
                static_cast<std::size_t>(index)
            );

            result.columns.push_back(name);
        }
    }

    auto records = table->heap->GetAllRecords();

    for (const auto& [rid, bytes] : records) {

        (void)rid;

        Row row = Deserialize(bytes);

        if (row.size() != schema.GetColumnCount()) {
            throw std::runtime_error(
                "Record does not match table schema"
            );
        }

        if (!EvaluateCondition(
            statement->where.get(),
            schema,
            row
        )) {
            continue;
        }

        Row output;

        for (std::size_t index : projection) {
            output.push_back(row[index]);
        }

        result.rows.push_back(std::move(output));
    }

    result.message =
        std::to_string(result.rows.size()) + " row(s) returned";

    return result;
}

ExecutionResult ExecutionEngine::ExecuteDelete(
    DeleteStatement* statement
) {

    TableInfo* table = catalog_->GetTable(
        statement->table_name
    );

    if (table == nullptr) {
        return ExecutionResult::Error(
            "Table does not exist: " + statement->table_name
        );
    }

    auto records = table->heap->GetAllRecords();

    std::size_t deleted = 0;

    for (const auto& [rid, bytes] : records) {

        Row row = Deserialize(bytes);

        if (EvaluateCondition(
            statement->where.get(),
            table->schema,
            row
        )) {

            if (table->heap->DeleteRecord(rid)) {
                ++deleted;
            }
        }
    }

    ExecutionResult result = ExecutionResult::Success(
        std::to_string(deleted) + " row(s) deleted"
    );

    result.affected_rows = deleted;

    return result;
}

}