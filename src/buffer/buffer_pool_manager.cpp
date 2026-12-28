#include "furadb/buffer/buffer_pool_manager.h"

#include <limits>
#include <stdexcept>

namespace furadb {

BufferPoolManager::BufferPoolManager(
    std::size_t pool_size,
    DiskManager* disk_manager
)
    : pool_size_(pool_size),
      pages_(pool_size),
      replacer_(pool_size),
      disk_manager_(disk_manager) {

    if (pool_size == 0 || disk_manager == nullptr) {
        throw std::invalid_argument(
            "Invalid BufferPoolManager configuration"
        );
    }

    for (FrameId i = 0; i < pool_size_; i++) {
        free_list_.push_back(i);
    }
}

bool BufferPoolManager::GetAvailableFrame(FrameId* frame_id) {

    if (!free_list_.empty()) {

        *frame_id = free_list_.front();

        free_list_.pop_front();

        return true;
    }

    return replacer_.Victim(frame_id);
}

void BufferPoolManager::ResetFrame(FrameId frame_id) {

    Page& page = pages_[frame_id];

    page.data_.fill(0);

    page.page_id_ = std::numeric_limits<PageId>::max();

    page.pin_count_ = 0;

    page.is_dirty_ = false;
}

Page* BufferPoolManager::FetchPage(PageId page_id) {

    std::lock_guard<std::mutex> lock(latch_);

    // Case 1: Page already exists in buffer pool.

    auto it = page_table_.find(page_id);

    if (it != page_table_.end()) {

        FrameId frame_id = it->second;

        Page& page = pages_[frame_id];

        page.pin_count_++;

        replacer_.Pin(frame_id);

        return &page;
    }

    // Case 2: Page is not in buffer pool.

    FrameId frame_id;

    if (!GetAvailableFrame(&frame_id)) {
        return nullptr;
    }

    Page& page = pages_[frame_id];

    // If the frame contains an old page, remove it.

    if (page.page_id_ != std::numeric_limits<PageId>::max()) {

        if (page.is_dirty_) {

            disk_manager_->WritePage(
                page.page_id_,
                page.data_.data()
            );
        }

        page_table_.erase(page.page_id_);
    }

    ResetFrame(frame_id);

    // Read requested page from disk.

    try {

        disk_manager_->ReadPage(
            page_id,
            page.data_.data()
        );

    }
    catch (...) {

        free_list_.push_back(frame_id);

        throw;
    }

    page.page_id_ = page_id;

    page.pin_count_ = 1;

    page.is_dirty_ = false;

    page_table_[page_id] = frame_id;

    return &page;
}

Page* BufferPoolManager::NewPage(PageId* page_id) {

    std::lock_guard<std::mutex> lock(latch_);

    FrameId frame_id;

    if (!GetAvailableFrame(&frame_id)) {
        return nullptr;
    }

    Page& page = pages_[frame_id];

    // Evict old page if this frame is occupied.

    if (page.page_id_ != std::numeric_limits<PageId>::max()) {

        if (page.is_dirty_) {

            disk_manager_->WritePage(
                page.page_id_,
                page.data_.data()
            );
        }

        page_table_.erase(page.page_id_);
    }

    ResetFrame(frame_id);

    try {

        PageId new_page_id = disk_manager_->AllocatePage();

        page.page_id_ = new_page_id;

        page.pin_count_ = 1;

        page.is_dirty_ = false;

        page_table_[new_page_id] = frame_id;

        *page_id = new_page_id;

        return &page;

    }
    catch (...) {

        free_list_.push_back(frame_id);

        throw;
    }
}

bool BufferPoolManager::UnpinPage(
    PageId page_id,
    bool is_dirty
) {

    std::lock_guard<std::mutex> lock(latch_);

    auto it = page_table_.find(page_id);

    if (it == page_table_.end()) {
        return false;
    }

    FrameId frame_id = it->second;

    Page& page = pages_[frame_id];

    if (page.pin_count_ <= 0) {
        return false;
    }

    if (is_dirty) {
        page.is_dirty_ = true;
    }

    page.pin_count_--;

    if (page.pin_count_ == 0) {
        replacer_.Unpin(frame_id);
    }

    return true;
}

bool BufferPoolManager::FlushPage(PageId page_id) {

    std::lock_guard<std::mutex> lock(latch_);

    auto it = page_table_.find(page_id);

    if (it == page_table_.end()) {
        return false;
    }

    FrameId frame_id = it->second;

    Page& page = pages_[frame_id];

    disk_manager_->WritePage(
        page_id,
        page.data_.data()
    );

    page.is_dirty_ = false;

    return true;
}

void BufferPoolManager::FlushAllPages() {

    std::lock_guard<std::mutex> lock(latch_);

    for (auto& [page_id, frame_id] : page_table_) {

        Page& page = pages_[frame_id];

        disk_manager_->WritePage(
            page_id,
            page.data_.data()
        );

        page.is_dirty_ = false;
    }
}

std::size_t BufferPoolManager::GetPoolSize() const {

    return pool_size_;
}
}