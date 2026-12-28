#pragma once

#include "furadb/common/types.h"

namespace furadb {

struct RID {

    PageId page_id;

    uint16_t slot_num;

    bool operator==(const RID& other) const {

        return page_id == other.page_id &&
               slot_num == other.slot_num;
    }

};

}