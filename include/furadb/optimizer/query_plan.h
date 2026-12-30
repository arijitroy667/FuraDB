#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "furadb/catalog/schema.h"
#include "furadb/execution/value.h"
#include "furadb/parser/ast.h"

namespace furadb {

struct SelectPlan {
    std::vector<std::size_t> projection;
    std::vector<std::string> output_columns;
    std::function<bool(const Row&)> predicate;
    bool predicate_is_constant{false};
    bool constant_predicate_value{true};
    std::string explanation;
};

class QueryOptimizer {
public:
    SelectPlan OptimizeSelect(const SelectStatement& statement,
                              const Schema& schema) const;
};

} // namespace furadb
