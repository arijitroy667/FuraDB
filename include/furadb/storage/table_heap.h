#pragma once

#include "furadb/storage/rid.h"
#include "furadb/storage/slotted_page.h"
#include "furadb/buffer/buffer_pool_manager.h"

#include <vector>
#include <utility>

namespace furadb {

class TableHeap {

public:

    explicit TableHeap(BufferPoolManager* buffer_pool);

    RID InsertRecord(const std::vector<char>& record);

    bool GetRecord(
        const RID& rid,
        std::vector<char>& record
    );

    bool DeleteRecord(const RID& rid);

    std::vector<std::pair<RID, std::vector<char>>>
    GetAllRecords();

private:

    BufferPoolManager* buffer_pool_;

    PageId first_page_id_;

    // Tracks all pages belonging to this table.
    std::vector<PageId> page_ids_;

};

}