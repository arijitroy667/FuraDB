#pragma once

#include "furadb/index/b_plus_tree_node.h"
#include "furadb/storage/rid.h"

#include <cstdint>

namespace furadb {

struct BPlusTreeLeafEntry {
    int32_t key;
    RID rid;
};

}  // namespace furadb
