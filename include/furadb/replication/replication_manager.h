#pragma once

#include <cstddef>
#include <mutex>

#include "furadb/recovery/log_manager.h"

namespace furadb {

struct ReplicationResult {
    std::size_t records_sent{0};
    LSN last_replicated_lsn{0};
    LSN replica_durable_lsn{0};
};

// In-process WAL replication coordinator. Network transport and leader election
// are intentionally outside this foundational milestone.
class ReplicationManager {
public:
    ReplicationResult ReplicateOnce(LogManager& primary, LogManager& replica);

private:
    std::mutex mutex_;
};

} // namespace furadb
