#include <cassert>
#include <filesystem>
#include <iostream>
#include <vector>

#include "furadb/common/constants.h"
#include "furadb/recovery/checkpoint_manager.h"
#include "furadb/recovery/recovery_manager.h"

using namespace furadb;

namespace {
std::vector<char> Image(char marker) {
    return std::vector<char>(PAGE_SIZE, marker);
}
}

int main() {
    const std::filesystem::path root = "test_data/recovery";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);

    const auto db_path = root / "database.db";
    const auto wal_path = root / "database.wal";

    PageId page_id = 0;
    {
        DiskManager disk(db_path.string());
        page_id = disk.AllocatePage();
        const auto initial = Image('A');
        disk.WritePage(page_id, initial.data());
        disk.Sync();
    }

    {
        LogManager log(wal_path);
        DiskManager disk(db_path.string());
        RecoveryManager recovery(&log, &disk);
        CheckpointManager checkpoints(&log, &disk);

        const auto initial = Image('A');
        const auto committed_image = Image('B');
        const auto loser_image = Image('C');

        LogRecord begin1;
        begin1.type = LogRecordType::BEGIN;
        begin1.transaction_id = 1;
        (void)log.Append(begin1);
        (void)recovery.ApplyPageUpdate(1, page_id, initial, committed_image);

        LogRecord commit;
        commit.type = LogRecordType::COMMIT;
        commit.transaction_id = 1;
        const LSN commit_lsn = log.Append(commit);
        log.FlushUpTo(commit_lsn);

        (void)checkpoints.CreateCheckpoint();

        LogRecord begin2;
        begin2.type = LogRecordType::BEGIN;
        begin2.transaction_id = 2;
        (void)log.Append(begin2);
        (void)recovery.ApplyPageUpdate(2, page_id, committed_image, loser_image);

        // Simulate process failure: T2 has no COMMIT record.
    }

    {
        LogManager log(wal_path);
        DiskManager disk(db_path.string());
        RecoveryManager recovery(&log, &disk);
        recovery.Recover();

        std::vector<char> actual(PAGE_SIZE);
        disk.ReadPage(page_id, actual.data());
        assert(actual == Image('B'));

        // Recovery must be repeatable after a successful prior recovery.
        recovery.Recover();
        disk.ReadPage(page_id, actual.data());
        assert(actual == Image('B'));
    }

    std::filesystem::remove_all(root);
    std::cout << "All recovery tests passed!\n";
    return 0;
}
