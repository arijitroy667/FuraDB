#pragma once

#include <vector>
#include <unordered_map>
#include <list>
#include <mutex>
#include <cstddef>

#include "furadb/storage/page.h"
#include "furadb/storage/disk_manager.h"
#include "furadb/buffer/lru_replacer.h"

namespace furadb {

class BufferPoolManager {

public:

    BufferPoolManager(
        std::size_t pool_size,
        DiskManager* disk_manager
    );

    Page* FetchPage(PageId page_id);

    Page* NewPage(PageId* page_id);

    bool UnpinPage(PageId page_id, bool is_dirty);

    bool FlushPage(PageId page_id);

    void FlushAllPages();

    std::size_t GetPoolSize() const;

private:

    bool GetAvailableFrame(FrameId* frame_id);

    void ResetFrame(FrameId frame_id);

    std::size_t pool_size_;

    std::vector<Page> pages_;

    std::unordered_map<PageId, FrameId> page_table_;

    std::list<FrameId> free_list_;

    LRUReplacer replacer_;

    DiskManager* disk_manager_;

    mutable std::mutex latch_;

};

}