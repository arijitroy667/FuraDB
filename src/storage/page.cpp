#include "furadb/storage/page.h"

namespace furadb {

Page::Page()
    : page_id_(std::numeric_limits<PageId>::max()),
      pin_count_(0),
      is_dirty_(false) {

    data_.fill(0);
}

char* Page::GetData() {
    return data_.data();
}

PageId Page::GetPageId() const {
    return page_id_;
}

bool Page::IsDirty() const {
    return is_dirty_;
}

int Page::GetPinCount() const {
    return pin_count_;
}

}