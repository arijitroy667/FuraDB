#pragma once

#include "furadb/index/index.h"
#include "furadb/index/b_plus_tree_node.h"
#include "furadb/storage/rid.h"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace furadb {

class BufferPoolManager;

// A disk-page-backed B+ tree for unique int32 keys and RID values.
//
// Metadata/reopen contract:
// - The constructor creates an empty tree and allocates a metadata page.
// - GetMetadataPageId() returns the page ID that must be saved by the caller.
// - To reopen an existing index, use the second constructor with that metadata
//   page ID. The metadata page stores the current root page ID.
// - The metadata page itself must remain allocated for the lifetime of the index.
class BPlusTree final : public Index {
public:
    explicit BPlusTree(BufferPoolManager* buffer_pool);

    BPlusTree(BufferPoolManager* buffer_pool, PageId metadata_page_id);

    bool Insert(int32_t key, const RID& rid) override;
    bool GetValue(int32_t key, RID& result) override;
    bool Remove(int32_t key) override;

    bool IsEmpty() const;
    PageId GetRootPageId() const;
    PageId GetMetadataPageId() const;

    // Returns all key/RID pairs in sorted key order.
    std::vector<std::pair<int32_t, RID>> ScanAll();

private:
    struct SplitResult {
        bool split{false};
        int32_t separator{0};
        PageId right_page_id{INVALID_PAGE_ID};
    };

    BufferPoolManager* buffer_pool_;
    PageId metadata_page_id_{INVALID_PAGE_ID};
    PageId root_page_id_{INVALID_PAGE_ID};

    void PersistRootPageId();
    void LoadRootPageId();

    PageId FindLeafPage(int32_t key);
    SplitResult InsertIntoPage(PageId page_id, int32_t key, const RID& rid);
    SplitResult InsertIntoParent(PageId left_page_id,
                                 int32_t separator,
                                 PageId right_page_id);

    bool ReadHeader(PageId page_id, BPlusTreeNodeHeader& header);
    bool WriteHeader(PageId page_id, const BPlusTreeNodeHeader& header);

    bool InitializeLeaf(PageId page_id, PageId parent_page_id);
    bool InitializeInternal(PageId page_id, PageId parent_page_id);

    bool UpdateParent(PageId child_page_id, PageId parent_page_id);
    bool RemoveFromLeaf(PageId leaf_page_id, int32_t key);

    static std::size_t LeafEntryOffset(uint16_t index);
    static std::size_t InternalKeyOffset(uint16_t index);
    static std::size_t InternalChildOffset(uint16_t index);
};

}  // namespace furadb
