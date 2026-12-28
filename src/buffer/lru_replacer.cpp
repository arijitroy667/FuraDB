#include "furadb/buffer/lru_replacer.h"

namespace furadb {

LRUReplacer::LRUReplacer(std::size_t capacity)
    : capacity_(capacity) {
}

bool LRUReplacer::Victim(FrameId* frame_id) {

    std::lock_guard<std::mutex> lock(latch_);

    if (lru_list_.empty()) {
        return false;
    }

    *frame_id = lru_list_.front();

    frame_map_.erase(*frame_id);

    lru_list_.pop_front();

    return true;
}

void LRUReplacer::Pin(FrameId frame_id) {

    std::lock_guard<std::mutex> lock(latch_);

    auto it = frame_map_.find(frame_id);

    if (it != frame_map_.end()) {

        lru_list_.erase(it->second);

        frame_map_.erase(it);
    }
}

void LRUReplacer::Unpin(FrameId frame_id) {

    std::lock_guard<std::mutex> lock(latch_);

    if (frame_map_.find(frame_id) != frame_map_.end()) {
        return;
    }

    if (lru_list_.size() >= capacity_) {
        return;
    }

    lru_list_.push_back(frame_id);

    auto it = std::prev(lru_list_.end());

    frame_map_[frame_id] = it;
}

std::size_t LRUReplacer::Size() const {

    std::lock_guard<std::mutex> lock(latch_);

    return lru_list_.size();
}

}