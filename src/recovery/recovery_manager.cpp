#include "furadb/recovery/recovery_manager.h"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

#include "furadb/common/constants.h"

namespace furadb {
namespace {

void PutLSN(std::vector<char>& bytes, std::size_t offset, LSN value) {
    for (std::size_t i = 0; i < sizeof(LSN); ++i) {
        bytes[offset + i] = static_cast<char>((value >> (i * 8U)) & 0xFFU);
    }
}

LSN GetLSN(const std::vector<char>& bytes, std::size_t offset) {
    LSN value = 0;
    for (std::size_t i = 0; i < sizeof(LSN); ++i) {
        value |= static_cast<LSN>(static_cast<unsigned char>(bytes[offset + i])) << (i * 8U);
    }
    return value;
}

struct TxnStatus {
    bool committed{false};
    bool ended{false};
    bool has_updates{false};
};

} // namespace

RecoveryManager::RecoveryManager(LogManager* log_manager, DiskManager* disk_manager)
    : log_manager_(log_manager), disk_manager_(disk_manager) {
    if (log_manager_ == nullptr || disk_manager_ == nullptr) {
        throw std::invalid_argument("RecoveryManager requires LogManager and DiskManager");
    }
}

LSN RecoveryManager::ApplyPageUpdate(TransactionId transaction_id,
                                     PageId page_id,
                                     const std::vector<char>& before_image,
                                     const std::vector<char>& after_image) {
    std::lock_guard<std::mutex> guard(mutex_);
    if (transaction_id == 0 || before_image.size() != PAGE_SIZE || after_image.size() != PAGE_SIZE) {
        throw std::invalid_argument("Page update requires a transaction and two full page images");
    }

    LogRecord record;
    record.type = LogRecordType::PAGE_UPDATE;
    record.transaction_id = transaction_id;
    record.page_id = page_id;
    record.payload.reserve(PAGE_SIZE * 2);
    record.payload.insert(record.payload.end(), before_image.begin(), before_image.end());
    record.payload.insert(record.payload.end(), after_image.begin(), after_image.end());

    const LSN lsn = log_manager_->Append(std::move(record));
    log_manager_->FlushUpTo(lsn); // WAL must be durable before the data page is written.
    disk_manager_->WritePage(page_id, after_image.data());
    return lsn;
}

void RecoveryManager::Recover() {
    std::lock_guard<std::mutex> guard(mutex_);
    const std::vector<LogRecord> records = log_manager_->ReadAll();

    std::unordered_map<TransactionId, TxnStatus> transactions;
    std::unordered_set<LSN> compensated_updates;

    // ANALYSIS: identify committed/ended transactions and updates already compensated.
    for (const auto& record : records) {
        auto& status = transactions[record.transaction_id];
        switch (record.type) {
            case LogRecordType::BEGIN: break;
            case LogRecordType::COMMIT: status.committed = true; break;
            case LogRecordType::END: status.ended = true; break;
            case LogRecordType::PAGE_UPDATE:
                status.has_updates = true;
                break;
            case LogRecordType::COMPENSATION:
                if (record.payload.size() != sizeof(LSN) + PAGE_SIZE) {
                    throw std::runtime_error("Invalid compensation record payload");
                }
                compensated_updates.insert(GetLSN(record.payload, 0));
                break;
            case LogRecordType::INSERT:
            case LogRecordType::UPDATE:
            case LogRecordType::DELETE:
            case LogRecordType::ABORT:
            case LogRecordType::CHECKPOINT:
                break;
        }
    }

    // REDO: replay full-page images in WAL order. Repeating a full-page write is idempotent.
    for (const auto& record : records) {
        if (record.type == LogRecordType::PAGE_UPDATE) {
            if (record.payload.size() != PAGE_SIZE * 2) {
                throw std::runtime_error("Invalid PAGE_UPDATE payload");
            }
            disk_manager_->WritePage(record.page_id, record.payload.data() + PAGE_SIZE);
        } else if (record.type == LogRecordType::COMPENSATION) {
            disk_manager_->WritePage(record.page_id, record.payload.data() + sizeof(LSN));
        }
    }

    // UNDO: walk backward. Each undo is logged and flushed before its page is restored.
    // If recovery crashes, the compensation record makes the next run repeatable.
    for (auto it = records.rbegin(); it != records.rend(); ++it) {
        const LogRecord& record = *it;
        if (record.type != LogRecordType::PAGE_UPDATE) {
            continue;
        }

        const auto status_it = transactions.find(record.transaction_id);
        if (status_it == transactions.end()) {
            continue;
        }
        const TxnStatus& status = status_it->second;
        if (status.committed || status.ended || compensated_updates.contains(record.lsn)) {
            continue;
        }
        if (record.payload.size() != PAGE_SIZE * 2) {
            throw std::runtime_error("Invalid PAGE_UPDATE payload during undo");
        }

        LogRecord compensation;
        compensation.type = LogRecordType::COMPENSATION;
        compensation.transaction_id = record.transaction_id;
        compensation.page_id = record.page_id;
        compensation.payload.resize(sizeof(LSN) + PAGE_SIZE);
        PutLSN(compensation.payload, 0, record.lsn);
        std::copy_n(record.payload.data(), PAGE_SIZE, compensation.payload.data() + sizeof(LSN));

        const LSN clr_lsn = log_manager_->Append(std::move(compensation));
        log_manager_->FlushUpTo(clr_lsn);
        disk_manager_->WritePage(record.page_id, record.payload.data());
        compensated_updates.insert(record.lsn);
    }

    // Mark loser transactions complete only after all their undo records are durable.
    for (const auto& [transaction_id, status] : transactions) {
        if (!status.committed && !status.ended && status.has_updates) {
            LogRecord end_record;
            end_record.type = LogRecordType::END;
            end_record.transaction_id = transaction_id;
            const LSN end_lsn = log_manager_->Append(std::move(end_record));
            log_manager_->FlushUpTo(end_lsn);
        }
    }
    disk_manager_->Sync();
}

} // namespace furadb
