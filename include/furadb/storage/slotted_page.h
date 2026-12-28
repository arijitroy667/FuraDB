#pragma once

#include <cstdint>
#include <cstring>
#include <optional>
#include <vector>

#include "furadb/common/constants.h"
#include "furadb/storage/rid.h"

namespace furadb {

class SlottedPage {

public:

    explicit SlottedPage(char* data);

    std::optional<uint16_t> InsertRecord(
        const std::vector<char>& record
    );

    bool GetRecord(
        uint16_t slot_num,
        std::vector<char>& record
    ) const;

    bool DeleteRecord(uint16_t slot_num);

    uint16_t GetSlotCount() const;

    uint16_t GetFreeSpace() const;

private:

    struct PageHeader {

        uint16_t slot_count;

        uint16_t free_space_start;

        uint16_t free_space_end;

        uint16_t reserved;

    };

    struct Slot {

        uint16_t offset;

        uint16_t length;

    };

    char* data_;

    PageHeader ReadHeader() const;

    void WriteHeader(const PageHeader& header);

    Slot ReadSlot(uint16_t slot_num) const;

    void WriteSlot(uint16_t slot_num, const Slot& slot);

};

}