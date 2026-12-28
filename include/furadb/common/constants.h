#pragma once

#include <cstddef>

namespace furadb {

constexpr std::size_t PAGE_SIZE = 4096;

constexpr std::size_t MAX_DATABASE_NAME_LENGTH = 64;

constexpr std::size_t MAX_TABLE_NAME_LENGTH = 64;

constexpr std::size_t MAX_COLUMN_NAME_LENGTH = 64;

}