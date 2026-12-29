#pragma once

#include <condition_variable>
#include <mutex>
#include <unordered_map>

#include "furadb/common/types.h"

namespace furadb {

enum class LockMode {
    SHARED,
    EXCLUSIVE
};

class LockManager {
public:
    LockManager() = default;

    LockManager(const LockManager&) = delete;
    LockManager& operator=(const LockManager&) = delete;

    // Acquire a shared lock on a page.
    // Returns false when the Wait-Die policy rejects the request.
    bool LockShared(TransactionId transaction_id, PageId page_id);

    // Acquire an exclusive lock on a page.
    // Also supports upgrading an existing shared lock.
    bool LockExclusive(TransactionId transaction_id, PageId page_id);

    // Release every lock held by a transaction.
    void UnlockAll(TransactionId transaction_id);

    // Check whether a transaction holds a lock on a page.
    bool HoldsLock(TransactionId transaction_id, PageId page_id) const;

    // Retrieve the current lock mode.
    bool GetLockMode(
        TransactionId transaction_id,
        PageId page_id,
        LockMode& mode
    ) const;

private:
    using PageLockMap =
        std::unordered_map<TransactionId, LockMode>;

    using TransactionLockMap =
        std::unordered_map<PageId, LockMode>;

    // Page -> transactions holding locks.
    std::unordered_map<PageId, PageLockMap> lock_table_;

    // Transaction -> pages locked by that transaction.
    std::unordered_map<TransactionId, TransactionLockMap> transaction_locks_;

    mutable std::mutex mutex_;

    std::condition_variable condition_variable_;

    // Checks whether a lock request conflicts with existing holders.
    bool HasConflictingHolders(
        TransactionId transaction_id,
        PageId page_id,
        LockMode requested_mode
    ) const;

    // Applies Wait-Die to the conflicting holders.
    bool ShouldWait(
        TransactionId transaction_id,
        PageId page_id,
        LockMode requested_mode
    ) const;

    // Records a granted lock.
    void GrantLock(
        TransactionId transaction_id,
        PageId page_id,
        LockMode mode
    );
};

} // namespace furadb