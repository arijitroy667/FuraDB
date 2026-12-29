#include "furadb/storage/table_heap.h"

#include <stdexcept>

namespace furadb {

TableHeap::TableHeap(BufferPoolManager* buffer_pool)
    : buffer_pool_(buffer_pool),
      first_page_id_(0) {

    if (buffer_pool_ == nullptr) {
        throw std::invalid_argument(
            "Buffer pool cannot be null"
        );
    }

    Page* page = buffer_pool_->NewPage(&first_page_id_);

    if (page == nullptr) {
        throw std::runtime_error(
            "Failed to allocate first table page"
        );
    }

    page_ids_.push_back(first_page_id_);

    SlottedPage slotted_page(page->GetData());

    buffer_pool_->UnpinPage(first_page_id_, true);
}

RID TableHeap::InsertRecord(
    const std::vector<char>& record
) {

    for (PageId page_id : page_ids_) {

        Page* page = buffer_pool_->FetchPage(page_id);

        if (page == nullptr) {
            throw std::runtime_error(
                "Failed to fetch table page"
            );
        }

        SlottedPage slotted_page(page->GetData());

        auto slot = slotted_page.InsertRecord(record);

        buffer_pool_->UnpinPage(
            page_id,
            slot.has_value()
        );

        if (slot.has_value()) {
            return RID{page_id, *slot};
        }
    }

    PageId new_page_id;

    Page* new_page = buffer_pool_->NewPage(&new_page_id);

    if (new_page == nullptr) {
        throw std::runtime_error(
            "Unable to allocate new table page"
        );
    }

    SlottedPage slotted_page(new_page->GetData());

    auto slot = slotted_page.InsertRecord(record);

    buffer_pool_->UnpinPage(new_page_id, true);

    if (!slot.has_value()) {
        throw std::runtime_error(
            "Record is too large for an empty page"
        );
    }

    page_ids_.push_back(new_page_id);

    return RID{new_page_id, *slot};
}

bool TableHeap::GetRecord(
    const RID& rid,
    std::vector<char>& record
) {

    Page* page = buffer_pool_->FetchPage(rid.page_id);

    if (page == nullptr) {
        return false;
    }

    SlottedPage slotted_page(page->GetData());

    bool success = slotted_page.GetRecord(
        rid.slot_num,
        record
    );

    buffer_pool_->UnpinPage(rid.page_id, false);

    return success;
}

bool TableHeap::DeleteRecord(const RID& rid) {

    Page* page = buffer_pool_->FetchPage(rid.page_id);

    if (page == nullptr) {
        return false;
    }

    SlottedPage slotted_page(page->GetData());

    bool success = slotted_page.DeleteRecord(
        rid.slot_num
    );

    buffer_pool_->UnpinPage(
        rid.page_id,
        success
    );

    return success;
}

std::vector<std::pair<RID, std::vector<char>>>
TableHeap::GetAllRecords() {

    std::vector<std::pair<RID, std::vector<char>>> records;

    for (PageId page_id : page_ids_) {

        Page* page = buffer_pool_->FetchPage(page_id);

        if (page == nullptr) {
            throw std::runtime_error(
                "Failed to fetch page during table scan"
            );
        }

        SlottedPage slotted_page(page->GetData());

        uint16_t slot_count = slotted_page.GetSlotCount();

        for (uint16_t slot = 0; slot < slot_count; ++slot) {

            std::vector<char> record;

            if (slotted_page.GetRecord(slot, record)) {

                records.push_back({
                    RID{page_id, slot},
                    std::move(record)
                });
            }
        }

        buffer_pool_->UnpinPage(page_id, false);
    }

    return records;
}

}