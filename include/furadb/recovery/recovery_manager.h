#pragma once

#include <cstddef>
#include <mutex>
#include <vector>

#include "furadb/recovery/log_manager.h"
#include "furadb/storage/disk_manager.h"

namespace furadb {

// A deliberately small, restartable undo/redo recovery manager.
// PAGE_UPDATE records contain [before-image][after-image], each PAGE_SIZE bytes.
// COMPENSATION records contain [target-LSN: uint64 little-endian][page image].
class RecoveryManager {
public:
    RecoveryManager(LogManager* log_manager, DiskManager* disk_manager);

    // Logs and flushes the update before writing the after-image to the data file.
    LSN ApplyPageUpdate(TransactionId transaction_id,
                        PageId page_id,
                        const std::vector<char>& before_image,
                        const std::vector<char>& after_image);

    // Replays history, then undoes transactions without a durable COMMIT/END.
    // Safe to run again if a previous recovery was interrupted.
    void Recover();

private:
    LogManager* log_manager_;
    DiskManager* disk_manager_;
    std::mutex mutex_;
};

} // namespace furadb
