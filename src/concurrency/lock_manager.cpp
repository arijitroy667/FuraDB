#include "furadb/concurrency/lock_manager.h"

namespace furadb {

bool LockManager::HasConflictingHolders(
    TransactionId transaction_id,
    PageId page_id,
    LockMode requested_mode
) const {

    auto page_it = lock_table_.find(page_id);

    if (page_it == lock_table_.end()) {
        return false;
    }

    for (const auto& [holder_id, holder_mode] : page_it->second) {

        // A transaction does not conflict with its own lock.
        if (holder_id == transaction_id) {
            continue;
        }

        // Shared locks are compatible with shared locks.
        if (requested_mode == LockMode::SHARED &&
            holder_mode == LockMode::SHARED) {
            continue;
        }

        return true;
    }

    return false;
}


bool LockManager::ShouldWait(
    TransactionId transaction_id,
    PageId page_id,
    LockMode requested_mode
) const {

    auto page_it = lock_table_.find(page_id);

    if (page_it == lock_table_.end()) {
        return false;
    }

    for (const auto& [holder_id, holder_mode] : page_it->second) {

        if (holder_id == transaction_id) {
            continue;
        }

        bool conflict = false;

        if (requested_mode == LockMode::EXCLUSIVE) {
            conflict = true;
        } else if (holder_mode == LockMode::EXCLUSIVE) {
            conflict = true;
        }

        if (!conflict) {
            continue;
        }

        /*
         * Wait-Die:
         *
         * Smaller transaction ID = older transaction.
         *
         * Older requester -> Wait.
         * Younger requester -> Die.
         *
         * If even one conflicting holder is older,
         * the requester must die.
         */

        if (transaction_id > holder_id) {
            return false;
        }
    }

    return true;
}


void LockManager::GrantLock(
    TransactionId transaction_id,
    PageId page_id,
    LockMode mode
) {

    auto& page_locks = lock_table_[page_id];

    auto existing = page_locks.find(transaction_id);

    if (existing != page_locks.end()) {

        // An exclusive lock cannot be downgraded here.
        if (existing->second == LockMode::EXCLUSIVE) {
            return;
        }

        // Upgrade shared lock to exclusive.
        if (mode == LockMode::EXCLUSIVE) {
            existing->second = LockMode::EXCLUSIVE;
        }

    } else {

        page_locks[transaction_id] = mode;
    }

    transaction_locks_[transaction_id][page_id] =
        page_locks[transaction_id];
}


bool LockManager::LockShared(
    TransactionId transaction_id,
    PageId page_id
) {

    std::unique_lock<std::mutex> lock(mutex_);

    while (true) {

        auto transaction_it =
            transaction_locks_.find(transaction_id);

        if (transaction_it != transaction_locks_.end()) {

            auto page_it = transaction_it->second.find(page_id);

            if (page_it != transaction_it->second.end()) {

                // An existing exclusive lock is sufficient.
                return true;
            }
        }

        if (!HasConflictingHolders(
                transaction_id,
                page_id,
                LockMode::SHARED)) {

            GrantLock(
                transaction_id,
                page_id,
                LockMode::SHARED
            );

            return true;
        }

        // Younger transaction must abort.
        if (!ShouldWait(
                transaction_id,
                page_id,
                LockMode::SHARED)) {

            return false;
        }

        // Older transaction waits.
        condition_variable_.wait(lock);
    }
}


bool LockManager::LockExclusive(
    TransactionId transaction_id,
    PageId page_id
) {

    std::unique_lock<std::mutex> lock(mutex_);

    while (true) {

        if (!HasConflictingHolders(
                transaction_id,
                page_id,
                LockMode::EXCLUSIVE)) {

            GrantLock(
                transaction_id,
                page_id,
                LockMode::EXCLUSIVE
            );

            return true;
        }

        // Apply Wait-Die.
        if (!ShouldWait(
                transaction_id,
                page_id,
                LockMode::EXCLUSIVE)) {

            return false;
        }

        // Older transaction waits for younger holders.
        condition_variable_.wait(lock);
    }
}


void LockManager::UnlockAll(TransactionId transaction_id) {

    std::lock_guard<std::mutex> lock(mutex_);

    auto transaction_it =
        transaction_locks_.find(transaction_id);

    if (transaction_it == transaction_locks_.end()) {
        return;
    }

    for (const auto& [page_id, mode] : transaction_it->second) {

        (void)mode;

        auto page_it = lock_table_.find(page_id);

        if (page_it == lock_table_.end()) {
            continue;
        }

        page_it->second.erase(transaction_id);

        if (page_it->second.empty()) {
            lock_table_.erase(page_it);
        }
    }

    transaction_locks_.erase(transaction_it);

    // Wake transactions waiting for released resources.
    condition_variable_.notify_all();
}


bool LockManager::HoldsLock(
    TransactionId transaction_id,
    PageId page_id
) const {

    std::lock_guard<std::mutex> lock(mutex_);

    auto transaction_it =
        transaction_locks_.find(transaction_id);

    if (transaction_it == transaction_locks_.end()) {
        return false;
    }

    return transaction_it->second.find(page_id) !=
           transaction_it->second.end();
}


bool LockManager::GetLockMode(
    TransactionId transaction_id,
    PageId page_id,
    LockMode& mode
) const {

    std::lock_guard<std::mutex> lock(mutex_);

    auto transaction_it =
        transaction_locks_.find(transaction_id);

    if (transaction_it == transaction_locks_.end()) {
        return false;
    }

    auto page_it = transaction_it->second.find(page_id);

    if (page_it == transaction_it->second.end()) {
        return false;
    }

    mode = page_it->second;

    return true;
}

} // namespace furadb