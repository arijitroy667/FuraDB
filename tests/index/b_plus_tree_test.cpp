#include "furadb/index/b_plus_tree.h"
#include "furadb/buffer/buffer_pool_manager.h"
#include "furadb/storage/disk_manager.h"

#include <cassert>
#include <cstdio>
#include <iostream>
#include <vector>

using namespace furadb;

int main() {
    const char* db_file = "furadb_bptree_test.db";
    std::remove(db_file);

    DiskManager disk_manager(db_file);
    BufferPoolManager bpm(32, &disk_manager);

    BPlusTree tree(&bpm);

    for (int32_t key = 0; key < 1000; ++key) {
        RID rid{static_cast<PageId>(key + 1), static_cast<uint16_t>(key % 100)};
        assert(tree.Insert(key, rid));
    }

    for (int32_t key = 0; key < 1000; ++key) {
        RID rid{};
        assert(tree.GetValue(key, rid));
        assert(rid.page_id == static_cast<PageId>(key + 1));
    }

    RID missing{};
    assert(!tree.GetValue(2000, missing));

    const auto all = tree.ScanAll();
    assert(all.size() == 1000);
    for (std::size_t i = 0; i < all.size(); ++i) {
        assert(all[i].first == static_cast<int32_t>(i));
    }

    for (int32_t key = 0; key < 1000; key += 2) {
        assert(tree.Remove(key));
    }

    for (int32_t key = 0; key < 1000; ++key) {
        RID rid{};
        if (key % 2 == 0) {
            assert(!tree.GetValue(key, rid));
        } else {
            assert(tree.GetValue(key, rid));
        }
    }

    bpm.FlushAllPages();
    disk_manager.Sync();
    std::remove(db_file);

    std::cout << "B+ tree basic test passed\n";
    return 0;
}
