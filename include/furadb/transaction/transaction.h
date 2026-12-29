#pragma once

#include <cstdint>

#include "furadb/common/types.h"

namespace furadb {

enum class TransactionState {
    ACTIVE,
    COMMITTED,
    ABORTED
};

class Transaction {
public:

    Transaction(
        TransactionId transaction_id,
        LSN begin_lsn
    )
        : transaction_id_(transaction_id),
          begin_lsn_(begin_lsn),
          last_lsn_(begin_lsn),
          state_(TransactionState::ACTIVE) {}

    TransactionId GetTransactionId() const {
        return transaction_id_;
    }

    LSN GetBeginLSN() const {
        return begin_lsn_;
    }

    LSN GetLastLSN() const {
        return last_lsn_;
    }

    TransactionState GetState() const {
        return state_;
    }

private:

    friend class TransactionManager;

    TransactionId transaction_id_;

    LSN begin_lsn_;

    LSN last_lsn_;

    TransactionState state_;
};

} // namespace furadb