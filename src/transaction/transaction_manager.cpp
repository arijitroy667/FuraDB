#include "furadb/transaction/transaction_manager.h"

#include <stdexcept>
#include <utility>

namespace furadb {

TransactionManager::TransactionManager(
    LogManager* log_manager
)
    : log_manager_(log_manager) {

    if (log_manager_ == nullptr) {
        throw std::invalid_argument(
            "TransactionManager requires a valid LogManager"
        );
    }
}


std::shared_ptr<Transaction>
TransactionManager::BeginTransaction() {

    std::lock_guard<std::mutex> lock(mutex_);

    const TransactionId transaction_id =
        next_transaction_id_++;

    LogRecord record;

    record.type = LogRecordType::BEGIN;

    record.transaction_id = transaction_id;

    const LSN begin_lsn = log_manager_->Append(
        std::move(record)
    );

    auto transaction = std::make_shared<Transaction>(
        transaction_id,
        begin_lsn
    );

    transactions_.emplace(
        transaction_id,
        transaction
    );

    return transaction;
}


LSN TransactionManager::AppendOperation(
    TransactionId transaction_id,
    LogRecordType type,
    PageId page_id,
    const std::vector<char>& payload
) {

    std::lock_guard<std::mutex> lock(mutex_);

    auto iterator = transactions_.find(transaction_id);

    if (iterator == transactions_.end()) {
        throw std::runtime_error(
            "Transaction does not exist"
        );
    }

    auto& transaction = iterator->second;

    if (transaction->state_ != TransactionState::ACTIVE) {
        throw std::runtime_error(
            "Cannot append operations to an inactive transaction"
        );
    }

    if (
        type != LogRecordType::INSERT &&
        type != LogRecordType::UPDATE &&
        type != LogRecordType::DELETE
    ) {
        throw std::invalid_argument(
            "AppendOperation only accepts INSERT, UPDATE or DELETE"
        );
    }

    LogRecord record;

    record.type = type;

    record.transaction_id = transaction_id;

    record.page_id = page_id;

    record.payload = payload;

    const LSN lsn = log_manager_->Append(
        std::move(record)
    );

    transaction->last_lsn_ = lsn;

    return lsn;
}


bool TransactionManager::CommitTransaction(
    TransactionId transaction_id
) {

    std::lock_guard<std::mutex> lock(mutex_);

    auto iterator = transactions_.find(transaction_id);

    if (iterator == transactions_.end()) {
        return false;
    }

    auto& transaction = iterator->second;

    if (transaction->state_ != TransactionState::ACTIVE) {
        return false;
    }

    LogRecord record;

    record.type = LogRecordType::COMMIT;

    record.transaction_id = transaction_id;

    const LSN commit_lsn = log_manager_->Append(
        std::move(record)
    );

    transaction->last_lsn_ = commit_lsn;

    // The COMMIT record must become durable before
    // the transaction is reported as committed.
    log_manager_->FlushUpTo(commit_lsn);

    transaction->state_ = TransactionState::COMMITTED;

    return true;
}


bool TransactionManager::AbortTransaction(
    TransactionId transaction_id
) {

    std::lock_guard<std::mutex> lock(mutex_);

    auto iterator = transactions_.find(transaction_id);

    if (iterator == transactions_.end()) {
        return false;
    }

    auto& transaction = iterator->second;

    if (transaction->state_ != TransactionState::ACTIVE) {
        return false;
    }

    LogRecord record;

    record.type = LogRecordType::ABORT;

    record.transaction_id = transaction_id;

    const LSN abort_lsn = log_manager_->Append(
        std::move(record)
    );

    transaction->last_lsn_ = abort_lsn;

    // Persist the abort decision.
    log_manager_->FlushUpTo(abort_lsn);

    transaction->state_ = TransactionState::ABORTED;

    return true;
}


std::shared_ptr<Transaction>
TransactionManager::GetTransaction(
    TransactionId transaction_id
) const {

    std::lock_guard<std::mutex> lock(mutex_);

    auto iterator = transactions_.find(transaction_id);

    if (iterator == transactions_.end()) {
        return nullptr;
    }

    return iterator->second;
}


std::vector<std::shared_ptr<Transaction>>
TransactionManager::GetAllTransactions() const {

    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<std::shared_ptr<Transaction>> result;

    result.reserve(transactions_.size());

    for (const auto& [id, transaction] : transactions_) {
        (void)id;

        result.push_back(transaction);
    }

    return result;
}

} // namespace furadb