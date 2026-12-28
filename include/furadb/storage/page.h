#pragma once

#include <array>
#include <cstddef>
#include <limits>

#include "furadb/common/constants.h"
#include "furadb/common/types.h"

namespace furadb {

class Page {

public:

    Page();

    char* GetData();

    PageId GetPageId() const;

    bool IsDirty() const;

    int GetPinCount() const;

private:

    friend class BufferPoolManager;

    std::array<char, PAGE_SIZE> data_;

    PageId page_id_;

    int pin_count_;

    bool is_dirty_;

};

}