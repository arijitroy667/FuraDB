#pragma once

#include "furadb/index/b_plus_tree_node.h"

#include <cstdint>

namespace furadb {

// Internal node layout:
//   child[0], key[0], child[1], key[1], ... key[n-1], child[n].
// The arrays are stored in the page payload by BPlusTree.
struct BPlusTreeInternalEntry {
    int32_t key;
    PageId right_child;
};

}  // namespace furadb
