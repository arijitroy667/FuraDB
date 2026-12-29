#include "furadb/concurrency/mvcc_manager.h"

#include <algorithm>

namespace furadb {

std::shared_ptr<MVCCTransaction>
MVCCManager::BeginTransaction() {

    std::lock_guard<std::mutex> lock(mutex_);

    auto transaction = std::make_shared<MVCCTransaction>();

    transaction->transaction_id = next_transaction_id_++;

    transaction->read_timestamp = global_timestamp_;

    transactions_[transaction->transaction_id] = transaction;

    return transaction;
}


bool MVCCManager::IsTransactionActive(
    MVCCTransactionId transaction_id
) const {

    auto it = transactions_.find(transaction_id);

    return it != transactions_.end() &&
           it->second->state == MVCCTransactionState::ACTIVE;
}


bool MVCCManager::HasWriteConflict(
    MVCCTransactionId transaction_id,
    const std::string& key
) const {

    auto chain_it = version_chains_.find(key);

    if (chain_it == version_chains_.end()) {
        return false;
    }

    auto version = chain_it->second;

    while (version != nullptr) {

        if (version->creator_transaction_id == transaction_id) {
            return false;
        }

        auto creator_it = transactions_.find(
            version->creator_transaction_id
        );

        if (creator_it != transactions_.end() &&
            creator_it->second->state == MVCCTransactionState::COMMITTED &&
            creator_it->second->commit_timestamp >
                transactions_.at(transaction_id)->read_timestamp) {

            return true;
        }

        version = version->previous;
    }

    return false;
}


std::shared_ptr<Version> MVCCManager::FindVisibleVersion(
    const MVCCTransaction& transaction,
    const std::string& key
) const {

    auto chain_it = version_chains_.find(key);

    if (chain_it == version_chains_.end()) {
        return nullptr;
    }

    auto version = chain_it->second;

    while (version != nullptr) {

        // Own uncommitted versions are visible to their creator.
        if (version->creator_transaction_id ==
            transaction.transaction_id) {

            return version->deleted ? nullptr : version;
        }

        auto creator_it = transactions_.find(
            version->creator_transaction_id
        );

        if (creator_it == transactions_.end()) {
            version = version->previous;
            continue;
        }

        const auto& creator = creator_it->second;

        if (creator->state == MVCCTransactionState::COMMITTED &&
            creator->commit_timestamp <= transaction.read_timestamp) {

            if (version->deleted) {
                return nullptr;
            }

            return version;
        }

        version = version->previous;
    }

    return nullptr;
}


bool MVCCManager::WriteVersion(
    MVCCTransactionId transaction_id,
    const std::string& key,
    const std::string& value,
    bool deleted
) {

    std::lock_guard<std::mutex> lock(mutex_);

    if (!IsTransactionActive(transaction_id)) {
        return false;
    }

    if (HasWriteConflict(transaction_id, key)) {
        return false;
    }

    auto transaction = transactions_.at(transaction_id);

    auto visible_version = FindVisibleVersion(
        *transaction,
        key
    );

    // Insert must not replace an existing visible value.
    if (!deleted && visible_version == nullptr) {

        auto chain_it = version_chains_.find(key);

        if (chain_it != version_chains_.end()) {

            auto latest = chain_it->second;

            while (latest != nullptr) {

                if (latest->creator_transaction_id != transaction_id) {

                    auto creator_it = transactions_.find(
                        latest->creator_transaction_id
                    );

                    if (creator_it != transactions_.end() &&
                        creator_it->second->state ==
                            MVCCTransactionState::COMMITTED &&
                        latest->creator_transaction_id != transaction_id) {

                        if (!latest->deleted) {
                            return false;
                        }

                        break;
                    }
                }

                latest = latest->previous;
            }
        }
    }

    // UPDATE and DELETE require an existing visible record.
    if (deleted && visible_version == nullptr) {
        return false;
    }

    auto new_version = std::make_shared<Version>();

    new_version->value = value;

    new_version->creator_transaction_id = transaction_id;

    new_version->begin_timestamp = 0;

    new_version->end_timestamp = INFINITY_TIMESTAMP;

    new_version->deleted = deleted;

    auto chain_it = version_chains_.find(key);

    if (chain_it != version_chains_.end()) {
        new_version->previous = chain_it->second;
    }

    version_chains_[key] = new_version;

    return true;
}


bool MVCCManager::Insert(
    MVCCTransactionId transaction_id,
    const std::string& key,
    const std::string& value
) {

    return WriteVersion(
        transaction_id,
        key,
        value,
        false
    );
}


bool MVCCManager::Update(
    MVCCTransactionId transaction_id,
    const std::string& key,
    const std::string& value
) {

    std::lock_guard<std::mutex> lock(mutex_);

    if (!IsTransactionActive(transaction_id)) {
        return false;
    }

    if (HasWriteConflict(transaction_id, key)) {
        return false;
    }

    auto transaction = transactions_.at(transaction_id);

    if (FindVisibleVersion(*transaction, key) == nullptr) {
        return false;
    }

    auto new_version = std::make_shared<Version>();

    new_version->value = value;

    new_version->creator_transaction_id = transaction_id;

    new_version->previous = version_chains_[key];

    version_chains_[key] = new_version;

    return true;
}


bool MVCCManager::Delete(
    MVCCTransactionId transaction_id,
    const std::string& key
) {

    return WriteVersion(
        transaction_id,
        key,
        "",
        true
    );
}


std::optional<std::string> MVCCManager::Read(
    MVCCTransactionId transaction_id,
    const std::string& key
) const {

    std::lock_guard<std::mutex> lock(mutex_);

    auto transaction_it = transactions_.find(transaction_id);

    if (transaction_it == transactions_.end()) {
        return std::nullopt;
    }

    const auto& transaction = transaction_it->second;

    if (transaction->state != MVCCTransactionState::ACTIVE) {
        return std::nullopt;
    }

    auto version = FindVisibleVersion(*transaction, key);

    if (version == nullptr) {
        return std::nullopt;
    }

    return version->value;
}


bool MVCCManager::CommitTransaction(
    MVCCTransactionId transaction_id
) {

    std::lock_guard<std::mutex> lock(mutex_);

    auto it = transactions_.find(transaction_id);

    if (it == transactions_.end() ||
        it->second->state != MVCCTransactionState::ACTIVE) {

        return false;
    }

    Timestamp commit_timestamp = ++global_timestamp_;

    it->second->commit_timestamp = commit_timestamp;

    it->second->state = MVCCTransactionState::COMMITTED;

    // Assign the commit timestamp to versions created by this transaction.
    for (auto& [key, head] : version_chains_) {

        (void)key;

        auto version = head;

        while (version != nullptr) {

            if (version->creator_transaction_id == transaction_id) {
                version->begin_timestamp = commit_timestamp;
            }

            version = version->previous;
        }
    }

    return true;
}


bool MVCCManager::AbortTransaction(
    MVCCTransactionId transaction_id
) {

    std::lock_guard<std::mutex> lock(mutex_);

    auto it = transactions_.find(transaction_id);

    if (it == transactions_.end() ||
        it->second->state != MVCCTransactionState::ACTIVE) {

        return false;
    }

    it->second->state = MVCCTransactionState::ABORTED;

    return true;
}


void MVCCManager::GarbageCollect() {

    std::lock_guard<std::mutex> lock(mutex_);

    Timestamp oldest_snapshot = global_timestamp_;

    for (const auto& [id, transaction] : transactions_) {

        (void)id;

        if (transaction->state == MVCCTransactionState::ACTIVE) {

            oldest_snapshot = std::min(
                oldest_snapshot,
                transaction->read_timestamp
            );
        }
    }

    for (auto& [key, head] : version_chains_) {

        (void)key;

        auto current = head;

        while (current != nullptr) {

            auto previous = current->previous;

            if (previous != nullptr) {

                auto creator_it = transactions_.find(
                    previous->creator_transaction_id
                );

                bool obsolete =
                    creator_it == transactions_.end() ||
                    creator_it->second->state ==
                        MVCCTransactionState::ABORTED ||
                    (creator_it->second->state ==
                        MVCCTransactionState::COMMITTED &&
                     creator_it->second->commit_timestamp <
                        oldest_snapshot);

                if (obsolete) {
                    current->previous = previous->previous;
                    continue;
                }
            }

            current = current->previous;
        }
    }
}


std::shared_ptr<MVCCTransaction>
MVCCManager::GetTransaction(
    MVCCTransactionId transaction_id
) const {

    std::lock_guard<std::mutex> lock(mutex_);

    auto it = transactions_.find(transaction_id);

    if (it == transactions_.end()) {
        return nullptr;
    }

    return it->second;
}


std::size_t MVCCManager::GetVersionCount(
    const std::string& key
) const {

    std::lock_guard<std::mutex> lock(mutex_);

    auto it = version_chains_.find(key);

    if (it == version_chains_.end()) {
        return 0;
    }

    std::size_t count = 0;

    auto version = it->second;

    while (version != nullptr) {
        ++count;
        version = version->previous;
    }

    return count;
}

} // namespace furadb