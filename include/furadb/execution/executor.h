#pragma once

#include <optional>

#include "furadb/execution/value.h"

namespace furadb {

class Executor {

public:

    virtual ~Executor() = default;

    virtual void Init() = 0;

    virtual std::optional<Row> Next() = 0;
};

} // namespace furadb