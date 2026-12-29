#include "furadb/transaction/transaction_manager.h"

#include <stdexcept>

#include "furadb/concurrency/lock_manager.h"

namespace furadb {

TransactionManager::TransactionManager(
    LogManager* log_manager,
    LockManager* lock_manager
)
    : log_manager_(log_manager),
      lock_manager_(lock_manager) {

    if (log_manager_ == nullptr) {
        throw std::invalid_argument(
            "TransactionManager requires a valid LogManager"
        );
    }
}


std::shared_ptr<Transaction>
TransactionManager::BeginTransaction() {

    std::lock_guard<std::mutex> lock(mutex_);

    TransactionId transaction_id =
        next_transaction_id_++;

    LogRecord record;

    record.transaction_id = transaction_id;
    record.type = LogRecordType::BEGIN;

    LSN begin_lsn = log_manager_->Append(record);

    auto transaction = std::make_shared<Transaction>(
        transaction_id,
        begin_lsn
    );

    transactions_[transaction_id] = transaction;

    return transaction;
}


LSN TransactionManager::AppendOperation(
    TransactionId transaction_id,
    LogRecordType type,
    PageId page_id,
    const std::vector<char>& payload
) {

    std::lock_guard<std::mutex> lock(mutex_);

    auto it = transactions_.find(transaction_id);

    if (it == transactions_.end()) {
        throw std::runtime_error(
            "Transaction does not exist"
        );
    }

    auto& transaction = it->second;

    if (transaction->GetState() != TransactionState::ACTIVE) {
        throw std::runtime_error(
            "Cannot append operations to an inactive transaction"
        );
    }

    if (type != LogRecordType::INSERT &&
        type != LogRecordType::UPDATE &&
        type != LogRecordType::DELETE) {

        throw std::invalid_argument(
            "Invalid transaction operation type"
        );
    }

    LogRecord record;

    record.transaction_id = transaction_id;
    record.page_id = page_id;
    record.type = type;
    record.payload = payload;

    LSN lsn = log_manager_->Append(record);

    transaction->last_lsn_ = lsn;

    return lsn;
}


bool TransactionManager::CommitTransaction(
    TransactionId transaction_id
) {

    std::lock_guard<std::mutex> lock(mutex_);

    auto it = transactions_.find(transaction_id);

    if (it == transactions_.end()) {
        return false;
    }

    auto& transaction = it->second;

    if (transaction->GetState() != TransactionState::ACTIVE) {
        return false;
    }

    LogRecord record;

    record.transaction_id = transaction_id;
    record.type = LogRecordType::COMMIT;

    LSN commit_lsn = log_manager_->Append(record);

    transaction->last_lsn_ = commit_lsn;

    // The commit must become durable before the transaction
    // is marked committed and its locks are released.
    log_manager_->FlushUpTo(commit_lsn);

    transaction->state_ = TransactionState::COMMITTED;

    if (lock_manager_ != nullptr) {
        lock_manager_->UnlockAll(transaction_id);
    }

    return true;
}


bool TransactionManager::AbortTransaction(
    TransactionId transaction_id
) {

    std::lock_guard<std::mutex> lock(mutex_);

    auto it = transactions_.find(transaction_id);

    if (it == transactions_.end()) {
        return false;
    }

    auto& transaction = it->second;

    if (transaction->GetState() != TransactionState::ACTIVE) {
        return false;
    }

    LogRecord record;

    record.transaction_id = transaction_id;
    record.type = LogRecordType::ABORT;

    LSN abort_lsn = log_manager_->Append(record);

    transaction->last_lsn_ = abort_lsn;

    log_manager_->FlushUpTo(abort_lsn);

    transaction->state_ = TransactionState::ABORTED;

    if (lock_manager_ != nullptr) {
        lock_manager_->UnlockAll(transaction_id);
    }

    return true;
}


std::shared_ptr<Transaction>
TransactionManager::GetTransaction(
    TransactionId transaction_id
) const {

    std::lock_guard<std::mutex> lock(mutex_);

    auto it = transactions_.find(transaction_id);

    if (it == transactions_.end()) {
        return nullptr;
    }

    return it->second;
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