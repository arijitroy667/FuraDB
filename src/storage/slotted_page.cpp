#include "furadb/storage/slotted_page.h"

#include <algorithm>
#include <stdexcept>

namespace furadb {

SlottedPage::SlottedPage(char* data)
    : data_(data) {

    PageHeader header;

    std::memcpy(
        &header,
        data_,
        sizeof(PageHeader)
    );

    // Initialize a previously empty page.

    if (header.free_space_start == 0 &&
        header.free_space_end == 0) {

        header.slot_count = 0;

        header.free_space_start = sizeof(PageHeader);

        header.free_space_end = PAGE_SIZE;

        header.reserved = 0;

        WriteHeader(header);
    }
}

SlottedPage::PageHeader SlottedPage::ReadHeader() const {

    PageHeader header{};

    std::memcpy(
        &header,
        data_,
        sizeof(PageHeader)
    );

    return header;
}

void SlottedPage::WriteHeader(
    const PageHeader& header
) {

    std::memcpy(
        data_,
        &header,
        sizeof(PageHeader)
    );
}

SlottedPage::Slot SlottedPage::ReadSlot(
    uint16_t slot_num
) const {

    std::size_t offset =
        sizeof(PageHeader) +
        slot_num * sizeof(Slot);

    Slot slot{};

    std::memcpy(
        &slot,
        data_ + offset,
        sizeof(Slot)
    );

    return slot;
}

void SlottedPage::WriteSlot(
    uint16_t slot_num,
    const Slot& slot
) {

    std::size_t offset =
        sizeof(PageHeader) +
        slot_num * sizeof(Slot);

    std::memcpy(
        data_ + offset,
        &slot,
        sizeof(Slot)
    );
}

std::optional<uint16_t> SlottedPage::InsertRecord(
    const std::vector<char>& record
) {

    PageHeader header = ReadHeader();

    const std::size_t required_space =
        record.size() + sizeof(Slot);

    const std::size_t available_space =
        header.free_space_end - header.free_space_start;

    if (record.empty() ||
        record.size() > UINT16_MAX ||
        required_space > available_space) {

        return std::nullopt;
    }

    // Allocate record data from the end.

    header.free_space_end -=
        static_cast<uint16_t>(record.size());

    std::memcpy(
        data_ + header.free_space_end,
        record.data(),
        record.size()
    );

    // Allocate a new slot.

    uint16_t slot_num = header.slot_count;

    Slot slot{

        header.free_space_end,

        static_cast<uint16_t>(record.size())

    };

    WriteSlot(slot_num, slot);

    header.slot_count++;

    header.free_space_start += sizeof(Slot);

    WriteHeader(header);

    return slot_num;
}

bool SlottedPage::GetRecord(
    uint16_t slot_num,
    std::vector<char>& record
) const {

    PageHeader header = ReadHeader();

    if (slot_num >= header.slot_count) {
        return false;
    }

    Slot slot = ReadSlot(slot_num);

    if (slot.length == 0) {
        return false;
    }

    record.resize(slot.length);

    std::memcpy(
        record.data(),
        data_ + slot.offset,
        slot.length
    );

    return true;
}

bool SlottedPage::DeleteRecord(uint16_t slot_num) {

    PageHeader header = ReadHeader();

    if (slot_num >= header.slot_count) {
        return false;
    }

    Slot slot = ReadSlot(slot_num);

    if (slot.length == 0) {
        return false;
    }

    slot.length = 0;

    WriteSlot(slot_num, slot);

    return true;
}

uint16_t SlottedPage::GetSlotCount() const {

    return ReadHeader().slot_count;
}

uint16_t SlottedPage::GetFreeSpace() const {

    PageHeader header = ReadHeader();

    return header.free_space_end -
           header.free_space_start;
}

}