#include <cassert>
#include <filesystem>
#include <iostream>

#include "furadb/recovery/log_manager.h"
#include "furadb/replication/replication_manager.h"

using namespace furadb;

int main() {
    const auto dir = std::filesystem::temp_directory_path() / "furadb_step15_replication_test";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);

    const auto primary_path = dir / "primary.wal";
    const auto replica_path = dir / "replica.wal";

    {
        LogManager primary(primary_path);
        LogManager replica(replica_path);
        ReplicationManager replication;

        LogRecord begin;
        begin.type = LogRecordType::BEGIN;
        begin.transaction_id = 1;
        const LSN begin_lsn = primary.Append(begin);

        LogRecord insert;
        insert.type = LogRecordType::INSERT;
        insert.transaction_id = 1;
        insert.payload = {'u', 's', 'e', 'r'};
        const LSN insert_lsn = primary.Append(insert);

        LogRecord commit;
        commit.type = LogRecordType::COMMIT;
        commit.transaction_id = 1;
        const LSN commit_lsn = primary.Append(commit);

        // Unflushed primary WAL must not be replicated yet.
        auto result = replication.ReplicateOnce(primary, replica);
        assert(result.records_sent == 0);

        primary.FlushUpTo(commit_lsn);
        result = replication.ReplicateOnce(primary, replica);
        assert(result.records_sent == 3);
        assert(result.last_replicated_lsn == commit_lsn);
        assert(replica.GetDurableLSN() == commit_lsn);

        // A second pass must not append duplicates.
        result = replication.ReplicateOnce(primary, replica);
        assert(result.records_sent == 0);
        assert(replica.ReadAll().size() == 3);
        assert(begin_lsn == 0);
        assert(insert_lsn > begin_lsn);
    }

    {
        // Reopening both WALs should preserve the append position and allow catch-up.
        LogManager primary(primary_path);
        LogManager replica(replica_path);
        ReplicationManager replication;

        LogRecord update;
        update.type = LogRecordType::UPDATE;
        update.transaction_id = 2;
        update.payload = {'c', 'a', 't', 'c', 'h', '-', 'u', 'p'};
        const LSN update_lsn = primary.Append(update);
        primary.FlushUpTo(update_lsn);

        const auto result = replication.ReplicateOnce(primary, replica);
        assert(result.records_sent == 1);
        assert(result.last_replicated_lsn == update_lsn);
        assert(replica.ReadAll().size() == 4);
    }

    std::filesystem::remove_all(dir);
    std::cout << "Replication tests passed\n";
    return 0;
}
