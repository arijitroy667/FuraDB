#include "furadb/storage/disk_manager.h"

#include "furadb/common/constants.h"

#include <array>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <limits>
#include <stdexcept>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace furadb {

DiskManager::DiskManager(const std::string& db_file)
    : fd_(-1), db_file_(db_file) {

    std::filesystem::path path(db_file_);

    if (!path.parent_path().empty()) {
        std::filesystem::create_directories(path.parent_path());
    }

    fd_ = ::open(db_file_.c_str(), O_RDWR | O_CREAT, 0644);

    if (fd_ == -1) {
        throw std::runtime_error(
            "Failed to open database file: " +
            std::string(std::strerror(errno))
        );
    }
}

DiskManager::~DiskManager() {

    if (fd_ != -1) {
        ::close(fd_);
    }
}

void DiskManager::WriteBytes(
    const char* data,
    std::size_t size,
    uint64_t offset
) {

    std::size_t written = 0;

    while (written < size) {

        ssize_t result = ::pwrite(
            fd_,
            data + written,
            size - written,
            static_cast<off_t>(offset + written)
        );

        if (result < 0) {

            if (errno == EINTR) {
                continue;
            }

            throw std::runtime_error("Failed to write page");
        }

        if (result == 0) {
            throw std::runtime_error("Zero-byte write");
        }

        written += static_cast<std::size_t>(result);
    }
}

void DiskManager::ReadBytes(
    char* data,
    std::size_t size,
    uint64_t offset
) const {

    std::size_t bytes_read = 0;

    while (bytes_read < size) {

        ssize_t result = ::pread(
            fd_,
            data + bytes_read,
            size - bytes_read,
            static_cast<off_t>(offset + bytes_read)
        );

        if (result < 0) {

            if (errno == EINTR) {
                continue;
            }

            throw std::runtime_error("Failed to read page");
        }

        if (result == 0) {
            throw std::runtime_error("Unexpected end of file");
        }

        bytes_read += static_cast<std::size_t>(result);
    }
}

PageId DiskManager::AllocatePage() {

    std::lock_guard<std::mutex> lock(latch_);

    uint32_t num_pages = GetNumPagesUnlocked();

    if (num_pages == std::numeric_limits<PageId>::max()) {
        throw std::runtime_error("Maximum number of pages reached");
    }

    PageId new_page_id = static_cast<PageId>(num_pages);

    std::array<char, PAGE_SIZE> zero_page{};

    uint64_t offset =
        static_cast<uint64_t>(new_page_id) * PAGE_SIZE;

    WriteBytes(zero_page.data(), PAGE_SIZE, offset);

    return new_page_id;
}

uint32_t DiskManager::GetNumPagesUnlocked() const {

    struct stat file_stat{};

    if (::fstat(fd_, &file_stat) == -1) {
        throw std::runtime_error("Failed to get file information");
    }

    if (file_stat.st_size % PAGE_SIZE != 0) {
        throw std::runtime_error("File is not page-aligned");
    }

    uint64_t num_pages =
        static_cast<uint64_t>(file_stat.st_size) / PAGE_SIZE;

    if (num_pages > std::numeric_limits<uint32_t>::max()) {
        throw std::runtime_error("Too many pages");
    }

    return static_cast<uint32_t>(num_pages);
}

uint32_t DiskManager::GetNumPages() {

    std::lock_guard<std::mutex> lock(latch_);

    return GetNumPagesUnlocked();
}

void DiskManager::ReadPage(
    PageId page_id,
    char* page_data
) {

    std::lock_guard<std::mutex> lock(latch_);

    if (page_id >= GetNumPagesUnlocked()) {
        throw std::runtime_error("Invalid Page ID");
    }

    uint64_t offset =
        static_cast<uint64_t>(page_id) * PAGE_SIZE;

    ReadBytes(page_data, PAGE_SIZE, offset);
}

void DiskManager::WritePage(
    PageId page_id,
    const char* page_data
) {

    std::lock_guard<std::mutex> lock(latch_);

    if (page_id >= GetNumPagesUnlocked()) {
        throw std::runtime_error("Invalid Page ID");
    }

    uint64_t offset =
        static_cast<uint64_t>(page_id) * PAGE_SIZE;

    WriteBytes(page_data, PAGE_SIZE, offset);
}

void DiskManager::Sync() {

    std::lock_guard<std::mutex> lock(latch_);

    if (::fsync(fd_) == -1) {
        throw std::runtime_error("Failed to synchronize database file");
    }
}

}