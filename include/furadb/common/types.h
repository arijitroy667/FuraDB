#ifndef ARIZDB_COMMON_TYPES_H
#define ARIZDB_COMMON_TYPES_H

#include <cstdint>

namespace arizdb {

using PageId = std::uint32_t;
using FrameId = std::uint32_t;
using TransactionId = std::uint64_t;

} // namespace arizdb

#endif // ARIZDB_COMMON_TYPES_H
