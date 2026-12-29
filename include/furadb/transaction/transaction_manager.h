#pragma once

#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "furadb/common/types.h"
#include "furadb/recovery/log_manager.h"
#include "furadb/transaction/transaction.h"

namespace furadb {

class TransactionManager {
public:

    explicit TransactionManager(LogManager* log_manager);

    TransactionManager(const TransactionManager&) = delete;

    TransactionManager& operator=(
        const TransactionManager&
    ) = delete;

    // Start a new transaction.
    std::shared_ptr<Transaction> BeginTransaction();

    // Append an operation belonging to a transaction.
    LSN AppendOperation(
        TransactionId transaction_id,
        LogRecordType type,
        PageId page_id,
        const std::vector<char>& payload
    );

    // Commit a transaction.
    bool CommitTransaction(
        TransactionId transaction_id
    );

    // Abort a transaction.
    bool AbortTransaction(
        TransactionId transaction_id
    );

    // Retrieve a transaction.
    std::shared_ptr<Transaction> GetTransaction(
        TransactionId transaction_id
    ) const;

    // Get all currently tracked transactions.
    std::vector<std::shared_ptr<Transaction>>
    GetAllTransactions() const;

private:

    LogManager* log_manager_;

    mutable std::mutex mutex_;

    TransactionId next_transaction_id_{1};

    std::unordered_map<
        TransactionId,
        std::shared_ptr<Transaction>
    > transactions_;

};

} // namespace furadb