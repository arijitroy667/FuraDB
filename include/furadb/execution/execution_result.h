#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "furadb/execution/value.h"

namespace furadb {

struct ExecutionResult {

    bool success{false};

    std::string message;

    std::vector<std::string> columns;

    std::vector<Row> rows;

    std::size_t affected_rows{0};

    static ExecutionResult Success(
        const std::string& message = "Query executed successfully"
    ) {
        ExecutionResult result;

        result.success = true;
        result.message = message;

        return result;
    }

    static ExecutionResult Error(
        const std::string& message
    ) {
        ExecutionResult result;

        result.success = false;
        result.message = message;

        return result;
    }
};

} // namespace furadb