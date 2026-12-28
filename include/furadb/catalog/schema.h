#pragma once

#include <string>
#include <vector>
#include <cstdint>

namespace furadb {

enum class TypeId {
    INT32,
    INT64,
    DOUBLE,
    BOOLEAN,
    VARCHAR
};

struct Column {

    std::string name;

    TypeId type;

    uint32_t length = 0;

};

class Schema {

public:

    explicit Schema(std::vector<Column> columns)
        : columns_(std::move(columns)) {
    }

    const std::vector<Column>& GetColumns() const {
        return columns_;
    }

    std::size_t GetColumnCount() const {
        return columns_.size();
    }

private:

    std::vector<Column> columns_;

};

}