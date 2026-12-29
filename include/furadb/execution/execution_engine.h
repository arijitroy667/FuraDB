#pragma once

#include "furadb/catalog/catalog_manager.h"
#include "furadb/execution/execution_result.h"
#include "furadb/execution/executor.h"
#include "furadb/parser/ast.h"

namespace furadb {

class ExecutionEngine {

public:

    explicit ExecutionEngine(CatalogManager* catalog);

    ExecutionResult Execute(Statement* statement);

private:

    ExecutionResult ExecuteCreateTable(
        CreateTableStatement* statement
    );

    ExecutionResult ExecuteInsert(
        InsertStatement* statement
    );

    ExecutionResult ExecuteSelect(
        SelectStatement* statement
    );

    ExecutionResult ExecuteDelete(
        DeleteStatement* statement
    );

    CatalogManager* catalog_;
};

} // namespace furadb