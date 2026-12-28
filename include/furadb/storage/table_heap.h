#pragma once

#include "furadb/storage/rid.h"
#include "furadb/storage/slotted_page.h"
#include "furadb/buffer/buffer_pool_manager.h"

#include <vector>

namespace furadb {

class TableHeap {

public:

    explicit TableHeap(
        BufferPoolManager* buffer_pool
    );

    RID InsertRecord(
        const std::vector<char>& record
    );

    bool GetRecord(
        const RID& rid,
        std::vector<char>& record
    );

    bool DeleteRecord(const RID& rid);

private:

    BufferPoolManager* buffer_pool_;

    PageId first_page_id_;

};

}