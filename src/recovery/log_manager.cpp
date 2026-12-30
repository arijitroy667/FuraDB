#include "furadb/recovery/log_manager.h"

#include <array>
#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <string>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace furadb {

namespace {

constexpr uint32_t LOG_MAGIC = 0x46555241;
constexpr uint16_t LOG_VERSION = 1;
constexpr std::size_t HEADER_SIZE = 40;

constexpr uint32_t MAX_RECORD_SIZE = 16 * 1024 * 1024;

void Put16(std::vector<char>& out, std::size_t offset, uint16_t value) {
    out[offset] = static_cast<char>(value & 0xFF);
    out[offset + 1] = static_cast<char>((value >> 8) & 0xFF);
}

void Put32(std::vector<char>& out, std::size_t offset, uint32_t value) {
    for (int i = 0; i < 4; ++i) {
        out[offset + i] =
            static_cast<char>((value >> (i * 8)) & 0xFF);
    }
}

void Put64(std::vector<char>& out, std::size_t offset, uint64_t value) {
    for (int i = 0; i < 8; ++i) {
        out[offset + i] =
            static_cast<char>((value >> (i * 8)) & 0xFF);
    }
}

uint16_t Get16(const char* data, std::size_t offset) {
    return static_cast<uint16_t>(
        static_cast<unsigned char>(data[offset]) |
        (static_cast<uint16_t>(
            static_cast<unsigned char>(data[offset + 1])
        ) << 8)
    );
}

uint32_t Get32(const char* data, std::size_t offset) {
    uint32_t value = 0;

    for (int i = 0; i < 4; ++i) {
        value |=
            static_cast<uint32_t>(
                static_cast<unsigned char>(data[offset + i])
            ) << (i * 8);
    }

    return value;
}

uint64_t Get64(const char* data, std::size_t offset) {
    uint64_t value = 0;

    for (int i = 0; i < 8; ++i) {
        value |=
            static_cast<uint64_t>(
                static_cast<unsigned char>(data[offset + i])
            ) << (i * 8);
    }

    return value;
}

uint32_t CalculateCRC32(const char* data, std::size_t size) {
    uint32_t crc = 0xFFFFFFFF;

    for (std::size_t i = 0; i < size; ++i) {
        crc ^= static_cast<unsigned char>(data[i]);

        for (int bit = 0; bit < 8; ++bit) {
            if (crc & 1) {
                crc = (crc >> 1) ^ 0xEDB88320;
            } else {
                crc >>= 1;
            }
        }
    }

    return ~crc;
}

std::vector<char> Serialize(const LogRecord& record) {

    if (record.payload.size() >
        MAX_RECORD_SIZE - HEADER_SIZE) {
        throw std::runtime_error("WAL record is too large");
    }

    const uint32_t total_size =
        static_cast<uint32_t>(HEADER_SIZE + record.payload.size());

    std::vector<char> bytes(total_size, 0);

    Put32(bytes, 0, LOG_MAGIC);
    Put16(bytes, 4, LOG_VERSION);
    Put16(bytes, 6, static_cast<uint16_t>(record.type));

    Put32(bytes, 8, total_size);

    Put64(bytes, 12, record.lsn);
    Put64(bytes, 20, record.transaction_id);

    Put32(bytes, 28, record.page_id);
    Put32(bytes, 32, static_cast<uint32_t>(record.payload.size()));

    Put32(bytes, 36, 0);

    std::copy(
        record.payload.begin(),
        record.payload.end(),
        bytes.begin() + HEADER_SIZE
    );

    const uint32_t checksum =
        CalculateCRC32(bytes.data(), bytes.size());

    Put32(bytes, 36, checksum);

    return bytes;
}

LogRecord Deserialize(const std::vector<char>& bytes) {

    if (bytes.size() < HEADER_SIZE) {
        throw std::runtime_error("Incomplete WAL header");
    }

    const uint32_t magic = Get32(bytes.data(), 0);
    const uint16_t version = Get16(bytes.data(), 4);

    if (magic != LOG_MAGIC) {
        throw std::runtime_error("Invalid WAL magic number");
    }

    if (version != LOG_VERSION) {
        throw std::runtime_error("Unsupported WAL version");
    }

    const uint32_t total_size = Get32(bytes.data(), 8);
    const uint32_t payload_size = Get32(bytes.data(), 32);

    if (total_size != bytes.size() ||
        payload_size != total_size - HEADER_SIZE ||
        total_size > MAX_RECORD_SIZE) {
        throw std::runtime_error("Invalid WAL record length");
    }

    const uint32_t stored_checksum = Get32(bytes.data(), 36);

    std::vector<char> checksum_data = bytes;

    Put32(checksum_data, 36, 0);

    const uint32_t calculated_checksum =
        CalculateCRC32(checksum_data.data(), checksum_data.size());

    if (stored_checksum != calculated_checksum) {
        throw std::runtime_error("WAL checksum mismatch");
    }

    LogRecord record;

    record.type =
        static_cast<LogRecordType>(Get16(bytes.data(), 6));

    record.lsn = Get64(bytes.data(), 12);

    record.transaction_id = Get64(bytes.data(), 20);

    record.page_id = Get32(bytes.data(), 28);

    record.payload.assign(
        bytes.begin() + HEADER_SIZE,
        bytes.end()
    );

    return record;
}

} // anonymous namespace


LogManager::LogManager(
    const std::filesystem::path& log_file
) {

    if (log_file.has_parent_path()) {
        std::filesystem::create_directories(
            log_file.parent_path()
        );
    }

    fd_ = ::open(
        log_file.c_str(),
        O_RDWR | O_CREAT,
        0644
    );

    if (fd_ < 0) {
        throw std::runtime_error(
            "Failed to open WAL file: " +
            std::string(std::strerror(errno))
        );
    }

    struct stat file_stat {};

    if (::fstat(fd_, &file_stat) != 0) {
        const std::string error = std::strerror(errno);
        ::close(fd_);
        fd_ = -1;
        throw std::runtime_error(
            "Failed to inspect WAL file: " + error
        );
    }

    if (file_stat.st_size < 0) {
        ::close(fd_);
        fd_ = -1;
        throw std::runtime_error("Invalid WAL file size");
    }

    next_lsn_ = static_cast<LSN>(file_stat.st_size);

    // Existing records are not assumed durable merely because
    // they survived a previous process lifetime.
    // Recovery will validate them before using them.
}


LogManager::~LogManager() {
    if (fd_ >= 0) {
        ::close(fd_);
    }
}


void LogManager::WriteAll(
    const char* data,
    std::size_t size,
    uint64_t offset
) {

    std::size_t written = 0;

    while (written < size) {

        const ssize_t result = ::pwrite(
            fd_,
            data + written,
            size - written,
            static_cast<off_t>(offset + written)
        );

        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }

            throw std::runtime_error(
                "WAL write failed: " +
                std::string(std::strerror(errno))
            );
        }

        if (result == 0) {
            throw std::runtime_error("WAL write made no progress");
        }

        written += static_cast<std::size_t>(result);
    }
}


void LogManager::ReadBytes(
    char* data,
    std::size_t size,
    uint64_t offset
) {

    std::size_t total_read = 0;

    while (total_read < size) {

        const ssize_t result = ::pread(
            fd_,
            data + total_read,
            size - total_read,
            static_cast<off_t>(offset + total_read)
        );

        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }

            throw std::runtime_error(
                "WAL read failed: " +
                std::string(std::strerror(errno))
            );
        }

        if (result == 0) {
            throw std::runtime_error("Unexpected end of WAL file");
        }

        total_read += static_cast<std::size_t>(result);
    }
}


LSN LogManager::Append(LogRecord record) {

    std::lock_guard<std::mutex> lock(mutex_);

    record.lsn = next_lsn_;

    const std::vector<char> bytes = Serialize(record);

    WriteAll(
        bytes.data(),
        bytes.size(),
        next_lsn_
    );

    const LSN appended_lsn = next_lsn_;

    next_lsn_ += bytes.size();

    last_lsn_ = appended_lsn;
    has_records_ = true;

    return appended_lsn;
}


void LogManager::FlushLocked() {

    if (::fsync(fd_) != 0) {
        throw std::runtime_error(
            "WAL fsync failed: " +
            std::string(std::strerror(errno))
        );
    }

    if (has_records_) {
        durable_lsn_ = last_lsn_;
        has_durable_records_ = true;
    }
}


void LogManager::FlushUpTo(LSN lsn) {

    std::lock_guard<std::mutex> lock(mutex_);

    if (!has_records_ || lsn <= durable_lsn_) {
        return;
    }

    if (lsn > last_lsn_) {
        throw std::runtime_error(
            "Cannot flush an LSN that has not been appended"
        );
    }

    // fsync makes all currently appended records durable.
    FlushLocked();
}


void LogManager::Flush() {

    std::lock_guard<std::mutex> lock(mutex_);

    FlushLocked();
}


LSN LogManager::GetDurableLSN() const {

    std::lock_guard<std::mutex> lock(mutex_);

    return durable_lsn_;
}


bool LogManager::HasDurableRecords() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return has_durable_records_;
}


LSN LogManager::GetLastLSN() const {

    std::lock_guard<std::mutex> lock(mutex_);

    return has_records_ ? last_lsn_ : 0;
}


std::vector<LogRecord> LogManager::ReadAll() {

    std::lock_guard<std::mutex> lock(mutex_);

    struct stat file_stat {};

    if (::fstat(fd_, &file_stat) != 0) {
        throw std::runtime_error("Failed to inspect WAL file");
    }

    const uint64_t file_size =
        static_cast<uint64_t>(file_stat.st_size);

    std::vector<LogRecord> records;

    uint64_t offset = 0;

    while (offset < file_size) {

        if (file_size - offset < HEADER_SIZE) {
            throw std::runtime_error(
                "Incomplete WAL header at end of file"
            );
        }

        std::array<char, HEADER_SIZE> header{};

        ReadBytes(
            header.data(),
            header.size(),
            offset
        );

        if (Get32(header.data(), 0) != LOG_MAGIC) {
            throw std::runtime_error(
                "Invalid WAL record at offset " +
                std::to_string(offset)
            );
        }

        const uint32_t total_size = Get32(header.data(), 8);

        if (total_size < HEADER_SIZE ||
            total_size > MAX_RECORD_SIZE) {
            throw std::runtime_error("Invalid WAL record size");
        }

        if (total_size > file_size - offset) {
            throw std::runtime_error(
                "Incomplete WAL record at end of file"
            );
        }

        std::vector<char> bytes(total_size);

        ReadBytes(
            bytes.data(),
            bytes.size(),
            offset
        );

        LogRecord record = Deserialize(bytes);

        if (record.lsn != offset) {
            throw std::runtime_error("Invalid WAL LSN sequence");
        }

        records.push_back(std::move(record));

        offset += total_size;
    }

    return records;
}


std::vector<LogRecord> LogManager::ReadFrom(LSN start_lsn) {

    std::lock_guard<std::mutex> lock(mutex_);

    struct stat file_stat {};
    if (::fstat(fd_, &file_stat) != 0) {
        throw std::runtime_error("Failed to inspect WAL file");
    }

    const uint64_t file_size = static_cast<uint64_t>(file_stat.st_size);
    if (start_lsn > file_size) {
        throw std::runtime_error("Requested WAL position is beyond end of file");
    }

    std::vector<LogRecord> records;
    uint64_t offset = 0;
    bool found_boundary = (start_lsn == 0);

    while (offset < file_size) {
        if (file_size - offset < HEADER_SIZE) {
            throw std::runtime_error("Incomplete WAL header at end of file");
        }

        std::array<char, HEADER_SIZE> header{};
        ReadBytes(header.data(), header.size(), offset);
        if (Get32(header.data(), 0) != LOG_MAGIC) {
            throw std::runtime_error("Invalid WAL record at offset " + std::to_string(offset));
        }

        const uint32_t total_size = Get32(header.data(), 8);
        if (total_size < HEADER_SIZE || total_size > MAX_RECORD_SIZE ||
            total_size > file_size - offset) {
            throw std::runtime_error("Invalid or incomplete WAL record");
        }

        std::vector<char> bytes(total_size);
        ReadBytes(bytes.data(), bytes.size(), offset);
        LogRecord record = Deserialize(bytes);
        if (record.lsn != offset) {
            throw std::runtime_error("Invalid WAL LSN sequence");
        }

        if (offset == start_lsn) found_boundary = true;
        if (offset >= start_lsn) records.push_back(std::move(record));
        offset += total_size;
    }

    if (!found_boundary && start_lsn != file_size) {
        throw std::runtime_error("Requested LSN is not a WAL record boundary");
    }
    return records;
}

LSN LogManager::GetNextLSN() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return next_lsn_;
}

} // namespace furadb