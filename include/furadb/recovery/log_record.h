#pragma once

#include <cstdint>
#include <vector>

#include "furadb/common/types.h"

namespace furadb {

enum class LogRecordType : uint16_t {
    BEGIN = 1,
    INSERT = 2,
    UPDATE = 3,
    DELETE = 4,
    COMMIT = 5,
    ABORT = 6,
    CHECKPOINT = 7,
    PAGE_UPDATE = 8,
    COMPENSATION = 9,
    END = 10
};

struct LogRecord {
    LSN lsn{0};

    TransactionId transaction_id{0};

    PageId page_id{0};

    LogRecordType type{LogRecordType::BEGIN};

    std::vector<char> payload;
};

} // namespace furadb