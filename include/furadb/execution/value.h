#pragma once

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace furadb {

using Value = std::variant<int64_t, std::string>;

using Row = std::vector<Value>;

} // namespace furadb