#pragma once

#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "furadb/common/types.h"
#include "furadb/recovery/log_manager.h"
#include "furadb/transaction/transaction.h"

namespace furadb {

class LockManager;

class TransactionManager {
public:

    explicit TransactionManager(
        LogManager* log_manager,
        LockManager* lock_manager = nullptr
    );

    TransactionManager(const TransactionManager&) = delete;

    TransactionManager& operator=(
        const TransactionManager&
    ) = delete;

    std::shared_ptr<Transaction> BeginTransaction();

    LSN AppendOperation(
        TransactionId transaction_id,
        LogRecordType type,
        PageId page_id,
        const std::vector<char>& payload
    );

    bool CommitTransaction(TransactionId transaction_id);

    bool AbortTransaction(TransactionId transaction_id);

    std::shared_ptr<Transaction> GetTransaction(
        TransactionId transaction_id
    ) const;

    std::vector<std::shared_ptr<Transaction>>
    GetAllTransactions() const;

private:

    LogManager* log_manager_;

    LockManager* lock_manager_;

    mutable std::mutex mutex_;

    TransactionId next_transaction_id_{1};

    std::unordered_map<
        TransactionId,
        std::shared_ptr<Transaction>
    > transactions_;
};

} // namespace furadb