#include "furadb/recovery/checkpoint_manager.h"

#include <stdexcept>

namespace furadb {

CheckpointManager::CheckpointManager(LogManager* log_manager, DiskManager* disk_manager)
    : log_manager_(log_manager), disk_manager_(disk_manager) {
    if (log_manager_ == nullptr || disk_manager_ == nullptr) {
        throw std::invalid_argument("CheckpointManager requires LogManager and DiskManager");
    }
}

LSN CheckpointManager::CreateCheckpoint() {
    // This implementation is a quiescent, fuzzy-free checkpoint: all updates
    // written through RecoveryManager are already WAL-durable and write-through.
    log_manager_->Flush();
    disk_manager_->Sync();

    LogRecord checkpoint;
    checkpoint.type = LogRecordType::CHECKPOINT;
    const LSN checkpoint_lsn = log_manager_->Append(std::move(checkpoint));
    log_manager_->FlushUpTo(checkpoint_lsn);
    return checkpoint_lsn;
}

} // namespace furadb
