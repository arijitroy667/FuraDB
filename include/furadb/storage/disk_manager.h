#pragma once

#include <string>
#include <mutex>

#include "furadb/common/types.h"

namespace furadb {

class DiskManager {
public:

    explicit DiskManager(const std::string& db_file);

    ~DiskManager();

    DiskManager(const DiskManager&) = delete;
    DiskManager& operator=(const DiskManager&) = delete;

    void ReadPage(PageId page_id, char* page_data);

    void WritePage(PageId page_id, const char* page_data);

    PageId AllocatePage();

    uint32_t GetNumPages();

    void Sync();

private:

    int fd_;

    std::string db_file_;

    std::mutex latch_;

    uint32_t GetNumPagesUnlocked() const;

    void WriteBytes(
        const char* data,
        std::size_t size,
        uint64_t offset
    );

    void ReadBytes(
        char* data,
        std::size_t size,
        uint64_t offset
    ) const;
};

}