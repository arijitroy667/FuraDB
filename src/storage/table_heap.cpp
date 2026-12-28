#include "furadb/storage/table_heap.h"

#include <stdexcept>

namespace furadb {

TableHeap::TableHeap(
    BufferPoolManager* buffer_pool
)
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

    SlottedPage slotted_page(page->GetData());

    buffer_pool_->UnpinPage(first_page_id_, true);
}

RID TableHeap::InsertRecord(
    const std::vector<char>& record
) {

    PageId current_page_id = first_page_id_;

    while (true) {

        Page* page = buffer_pool_->FetchPage(
            current_page_id
        );

        if (page == nullptr) {
            throw std::runtime_error(
                "Failed to fetch page"
            );
        }

        SlottedPage slotted_page(page->GetData());

        auto slot_num = slotted_page.InsertRecord(record);

        buffer_pool_->UnpinPage(
            current_page_id,
            slot_num.has_value()
        );

        if (slot_num.has_value()) {

            return RID{
                current_page_id,
                *slot_num
            };
        }

        // No room in the current page.
        // For this first version, allocate another page.

        PageId new_page_id;

        Page* new_page = buffer_pool_->NewPage(
            &new_page_id
        );

        if (new_page == nullptr) {
            throw std::runtime_error(
                "Unable to allocate new table page"
            );
        }

        SlottedPage new_slotted_page(
            new_page->GetData()
        );

        auto new_slot = new_slotted_page.InsertRecord(record);

        buffer_pool_->UnpinPage(new_page_id, true);

        if (!new_slot.has_value()) {
            throw std::runtime_error(
                "Record is too large for an empty page"
            );
        }

        return RID{
            new_page_id,
            *new_slot
        };
    }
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

}