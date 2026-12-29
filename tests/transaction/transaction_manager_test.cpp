#include <cassert>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <vector>

#include "furadb/recovery/log_manager.h"
#include "furadb/transaction/transaction_manager.h"

using namespace furadb;

int main() {
    const std::filesystem::path log_path =
        std::filesystem::temp_directory_path() /
        "furadb_transaction_test.log";

    std::filesystem::remove(log_path);

    TransactionId txn1_id = 0;
    TransactionId txn2_id = 0;

    {
        LogManager log_manager(log_path);
        TransactionManager transaction_manager(&log_manager);

        // Begin two transactions.
        auto txn1 = transaction_manager.BeginTransaction();
        auto txn2 = transaction_manager.BeginTransaction();

        assert(txn1 != nullptr);
        assert(txn2 != nullptr);

        txn1_id = txn1->GetTransactionId();
        txn2_id = txn2->GetTransactionId();

        assert(txn1_id != txn2_id);

        assert(txn1->GetState() == TransactionState::ACTIVE);
        assert(txn2->GetState() == TransactionState::ACTIVE);

        // Append an INSERT operation to transaction 1.
        std::vector<char> payload = {'t', 'e', 's', 't'};

        LSN insert_lsn = transaction_manager.AppendOperation(
            txn1_id,
            LogRecordType::INSERT,
            1,
            payload
        );

        assert(txn1->GetLastLSN() == insert_lsn);

        // Commit transaction 1.
        assert(transaction_manager.CommitTransaction(txn1_id));

        assert(txn1->GetState() == TransactionState::COMMITTED);

        // Verify that the commit record is durable.
        assert(log_manager.GetDurableLSN() >= txn1->GetLastLSN());

        // Appending an operation to a committed transaction
        // must throw std::runtime_error.
        bool rejected_operation = false;

        try {
            transaction_manager.AppendOperation(
                txn1_id,
                LogRecordType::INSERT,
                2,
                payload
            );
        } catch (const std::runtime_error&) {
            rejected_operation = true;
        }

        assert(rejected_operation);

        // A committed transaction cannot be aborted.
        assert(!transaction_manager.AbortTransaction(txn1_id));

        // Abort transaction 2.
        assert(transaction_manager.AbortTransaction(txn2_id));

        assert(txn2->GetState() == TransactionState::ABORTED);

        // An aborted transaction cannot be committed.
        assert(!transaction_manager.CommitTransaction(txn2_id));

        // Unknown transaction IDs must be rejected.
        assert(!transaction_manager.CommitTransaction(9999));
        assert(!transaction_manager.AbortTransaction(9999));

        // Verify transaction lookup.
        assert(transaction_manager.GetTransaction(txn1_id) != nullptr);
        assert(transaction_manager.GetTransaction(txn2_id) != nullptr);
        assert(transaction_manager.GetTransaction(9999) == nullptr);

        // Verify WAL records.
        std::vector<LogRecord> records = log_manager.ReadAll();

        // Expected sequence:
        // 1. BEGIN  - Transaction 1
        // 2. BEGIN  - Transaction 2
        // 3. INSERT - Transaction 1
        // 4. COMMIT - Transaction 1
        // 5. ABORT  - Transaction 2

        assert(records.size() == 5);

        assert(records[0].type == LogRecordType::BEGIN);
        assert(records[1].type == LogRecordType::BEGIN);
        assert(records[2].type == LogRecordType::INSERT);
        assert(records[3].type == LogRecordType::COMMIT);
        assert(records[4].type == LogRecordType::ABORT);

        assert(records[0].transaction_id == txn1_id);
        assert(records[1].transaction_id == txn2_id);
        assert(records[2].transaction_id == txn1_id);
        assert(records[3].transaction_id == txn1_id);
        assert(records[4].transaction_id == txn2_id);
    }

    // Reopen the WAL and verify persistence.
    {
        LogManager log_manager(log_path);

        std::vector<LogRecord> records = log_manager.ReadAll();

        assert(records.size() == 5);

        assert(records[0].type == LogRecordType::BEGIN);
        assert(records[1].type == LogRecordType::BEGIN);
        assert(records[2].type == LogRecordType::INSERT);
        assert(records[3].type == LogRecordType::COMMIT);
        assert(records[4].type == LogRecordType::ABORT);

        assert(records[3].transaction_id == txn1_id);
        assert(records[4].transaction_id == txn2_id);
    }

    std::filesystem::remove(log_path);

    std::cout << "All TransactionManager tests passed!\n";

    return 0;
}