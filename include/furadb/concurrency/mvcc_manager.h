#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace furadb {

using Timestamp = uint64_t;
using MVCCTransactionId = uint64_t;

constexpr Timestamp INFINITY_TIMESTAMP = UINT64_MAX;

enum class MVCCTransactionState {
    ACTIVE,
    COMMITTED,
    ABORTED
};

struct MVCCTransaction {
    MVCCTransactionId transaction_id{0};

    Timestamp read_timestamp{0};

    Timestamp commit_timestamp{0};

    MVCCTransactionState state{
        MVCCTransactionState::ACTIVE
    };
};

struct Version {
    std::string value;

    MVCCTransactionId creator_transaction_id{0};

    Timestamp begin_timestamp{0};

    Timestamp end_timestamp{INFINITY_TIMESTAMP};

    bool deleted{false};

    std::shared_ptr<Version> previous;
};

class MVCCManager {
public:

    MVCCManager() = default;

    MVCCManager(const MVCCManager&) = delete;

    MVCCManager& operator=(const MVCCManager&) = delete;

    std::shared_ptr<MVCCTransaction> BeginTransaction();

    bool CommitTransaction(MVCCTransactionId transaction_id);

    bool AbortTransaction(MVCCTransactionId transaction_id);

    bool Insert(
        MVCCTransactionId transaction_id,
        const std::string& key,
        const std::string& value
    );

    bool Update(
        MVCCTransactionId transaction_id,
        const std::string& key,
        const std::string& value
    );

    bool Delete(
        MVCCTransactionId transaction_id,
        const std::string& key
    );

    std::optional<std::string> Read(
        MVCCTransactionId transaction_id,
        const std::string& key
    ) const;

    void GarbageCollect();

    std::shared_ptr<MVCCTransaction> GetTransaction(
        MVCCTransactionId transaction_id
    ) const;

    std::size_t GetVersionCount(const std::string& key) const;

private:

    mutable std::mutex mutex_;

    Timestamp global_timestamp_{1};

    MVCCTransactionId next_transaction_id_{1};

    std::unordered_map<
        MVCCTransactionId,
        std::shared_ptr<MVCCTransaction>
    > transactions_;

    std::unordered_map<
        std::string,
        std::shared_ptr<Version>
    > version_chains_;

    bool IsTransactionActive(
        MVCCTransactionId transaction_id
    ) const;

    bool HasWriteConflict(
        MVCCTransactionId transaction_id,
        const std::string& key
    ) const;

    std::shared_ptr<Version> FindVisibleVersion(
        const MVCCTransaction& transaction,
        const std::string& key
    ) const;

    bool WriteVersion(
        MVCCTransactionId transaction_id,
        const std::string& key,
        const std::string& value,
        bool deleted
    );
};

} // namespace furadb