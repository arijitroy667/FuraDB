#pragma once

#include "furadb/recovery/log_manager.h"
#include "furadb/storage/disk_manager.h"

namespace furadb {

class CheckpointManager {
public:
    CheckpointManager(LogManager* log_manager, DiskManager* disk_manager);
    LSN CreateCheckpoint();

private:
    LogManager* log_manager_;
    DiskManager* disk_manager_;
};

} // namespace furadb
