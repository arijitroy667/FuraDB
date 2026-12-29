#pragma once

#include "furadb/storage/rid.h"

#include <cstdint>

namespace furadb {

class Index {
public:
    virtual ~Index() = default;

    virtual bool Insert(int32_t key, const RID& rid) = 0;
    virtual bool GetValue(int32_t key, RID& result) = 0;
    virtual bool Remove(int32_t key) = 0;
};

}  // namespace furadb
