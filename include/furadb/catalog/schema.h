#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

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

    TypeId type{TypeId::INT32};

    uint32_t length{0};

};

class Schema {

public:

    explicit Schema(std::vector<Column> columns)
        : columns_(std::move(columns)) {

        if (columns_.empty()) {
            throw std::invalid_argument(
                "Schema must contain at least one column"
            );
        }
    }

    const std::vector<Column>& GetColumns() const {
        return columns_;
    }

    std::size_t GetColumnCount() const {
        return columns_.size();
    }

    int GetColumnIndex(const std::string& name) const {

        for (std::size_t i = 0; i < columns_.size(); ++i) {

            if (columns_[i].name == name) {
                return static_cast<int>(i);
            }
        }

        return -1;
    }

private:

    std::vector<Column> columns_;

};

}