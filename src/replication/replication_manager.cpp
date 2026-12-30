#include "furadb/replication/replication_manager.h"

#include <stdexcept>

namespace furadb {

ReplicationResult ReplicationManager::ReplicateOnce(
    LogManager& primary,
    LogManager& replica
) {
    std::lock_guard<std::mutex> guard(mutex_);

    const LSN replica_next_lsn = replica.GetNextLSN();
    if (!primary.HasDurableRecords()) {
        return ReplicationResult{0, replica_next_lsn, replica.GetDurableLSN()};
    }
    const LSN primary_durable_lsn = primary.GetDurableLSN();
    const auto pending = primary.ReadFrom(replica_next_lsn);

    ReplicationResult result;
    result.last_replicated_lsn = replica_next_lsn == 0 ? 0 : replica_next_lsn;

    for (const LogRecord& source_record : pending) {
        // A primary record is eligible only after it has been flushed locally.
        if (source_record.lsn > primary_durable_lsn) break;

        const LSN replica_lsn = replica.Append(source_record);
        if (replica_lsn != source_record.lsn) {
            throw std::runtime_error(
                "Replication position mismatch: primary and replica WAL histories diverged"
            );
        }

        ++result.records_sent;
        result.last_replicated_lsn = source_record.lsn;
    }

    if (result.records_sent > 0) {
        replica.FlushUpTo(result.last_replicated_lsn);
    }

    result.replica_durable_lsn = replica.GetDurableLSN();
    return result;
}

} // namespace furadb
