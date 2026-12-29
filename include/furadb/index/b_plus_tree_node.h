#pragma once

#include "furadb/common/types.h"

#include <cstdint>

namespace furadb {

enum class NodeType : uint8_t {
    INVALID = 0,
    LEAF = 1,
    INTERNAL = 2
};

// This is the on-page header used by the educational B+ tree.
// Fields are copied with memcpy rather than accessed through a cast.
struct BPlusTreeNodeHeader {
    NodeType type{NodeType::INVALID};
    uint8_t reserved{0};
    uint16_t size{0};
    uint16_t max_size{0};
    uint16_t reserved2{0};
    PageId parent_page_id{0};
    PageId next_page_id{0};  // Used by leaves; invalid_page_id means no sibling.
};

inline constexpr PageId INVALID_PAGE_ID = UINT32_MAX;
inline constexpr uint16_t BTREE_LEAF_MAX_SIZE = 250;
inline constexpr uint16_t BTREE_INTERNAL_MAX_SIZE = 250;

}  // namespace furadb
