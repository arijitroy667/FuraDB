#pragma once

#include <cstdint>
#include <filesystem>
#include <mutex>
#include <vector>

#include "furadb/common/types.h"
#include "furadb/recovery/log_record.h"

namespace furadb {

class LogManager {
public:

    explicit LogManager(const std::filesystem::path& log_file);

    ~LogManager();

    LogManager(const LogManager&) = delete;
    LogManager& operator=(const LogManager&) = delete;

    // Append a log record and return its LSN.
    LSN Append(LogRecord record);

    // Make all records up to the requested LSN durable.
    void FlushUpTo(LSN lsn);

    // Flush the entire log.
    void Flush();

    // Read all valid log records.
    std::vector<LogRecord> ReadAll();

    // Return the latest durable LSN.
    LSN GetDurableLSN() const;

    // Return the latest appended LSN.
    LSN GetLastLSN() const;

private:

    int fd_{-1};

    mutable std::mutex mutex_;

    LSN next_lsn_{0};

    LSN last_lsn_{0};

    LSN durable_lsn_{0};

    bool has_records_{false};

    void WriteAll(
        const char* data,
        std::size_t size,
        uint64_t offset
    );

    void ReadBytes(
        char* data,
        std::size_t size,
        uint64_t offset
    );

    void FlushLocked();

};

} // namespace furadb