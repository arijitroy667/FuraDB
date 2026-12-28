#pragma once

#include <list>
#include <unordered_map>
#include <mutex>

#include "furadb/common/types.h"

namespace furadb {

class LRUReplacer {

public:

    explicit LRUReplacer(std::size_t capacity);

    bool Victim(FrameId* frame_id);

    void Pin(FrameId frame_id);

    void Unpin(FrameId frame_id);

    std::size_t Size() const;

private:

    std::size_t capacity_;

    std::list<FrameId> lru_list_;

    std::unordered_map<
        FrameId,
        std::list<FrameId>::iterator
    > frame_map_;

    mutable std::mutex latch_;

};

}