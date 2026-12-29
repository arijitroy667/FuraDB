#include <cassert>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <thread>

#include "furadb/concurrency/lock_manager.h"
#include "furadb/recovery/log_manager.h"
#include "furadb/transaction/transaction_manager.h"

using namespace furadb;

int main() {

    LockManager lock_manager;

    // ----------------------------------------
    // TEST 1: Multiple shared locks
    // ----------------------------------------

    assert(lock_manager.LockShared(1, 10));
    assert(lock_manager.LockShared(2, 10));
    assert(lock_manager.LockShared(3, 10));

    assert(lock_manager.HoldsLock(1, 10));
    assert(lock_manager.HoldsLock(2, 10));
    assert(lock_manager.HoldsLock(3, 10));

    LockMode mode;

    assert(lock_manager.GetLockMode(1, 10, mode));
    assert(mode == LockMode::SHARED);

    lock_manager.UnlockAll(1);
    lock_manager.UnlockAll(2);
    lock_manager.UnlockAll(3);


    // ----------------------------------------
    // TEST 2: Exclusive lock blocks younger
    // transaction
    // ----------------------------------------

    assert(lock_manager.LockExclusive(1, 20));

    // Transaction 2 is younger than transaction 1.
    // Wait-Die must reject its request.

    assert(!lock_manager.LockShared(2, 20));

    assert(!lock_manager.HoldsLock(2, 20));

    lock_manager.UnlockAll(1);


    // ----------------------------------------
    // TEST 3: Shared-to-exclusive upgrade
    // ----------------------------------------

    assert(lock_manager.LockShared(10, 30));

    assert(lock_manager.LockExclusive(10, 30));

    assert(lock_manager.GetLockMode(10, 30, mode));

    assert(mode == LockMode::EXCLUSIVE);

    lock_manager.UnlockAll(10);


    // ----------------------------------------
    // TEST 4: Older transaction waits
    // ----------------------------------------

    assert(lock_manager.LockExclusive(20, 40));

    bool older_acquired = false;

    std::thread waiting_thread([&]() {

        // Transaction 10 is older than transaction 20.
        // Therefore it must wait rather than abort.

        older_acquired = lock_manager.LockExclusive(10, 40);

    });

    std::this_thread::sleep_for(
        std::chrono::milliseconds(100)
    );

    // Transaction 10 should still be waiting.
    assert(!older_acquired);

    // Release the lock held by transaction 20.
    lock_manager.UnlockAll(20);

    waiting_thread.join();

    assert(older_acquired);

    lock_manager.UnlockAll(10);


    // ----------------------------------------
    // TEST 5: Commit releases locks
    // ----------------------------------------

    const auto log_path =
        std::filesystem::temp_directory_path() /
        "furadb_lock_transaction_test.log";

    std::filesystem::remove(log_path);

    {
        LogManager log_manager(log_path);

        TransactionManager transaction_manager(
            &log_manager,
            &lock_manager
        );

        auto transaction =
            transaction_manager.BeginTransaction();

        TransactionId txn_id =
            transaction->GetTransactionId();

        assert(lock_manager.LockExclusive(txn_id, 50));

        assert(lock_manager.HoldsLock(txn_id, 50));

        assert(transaction_manager.CommitTransaction(txn_id));

        assert(!lock_manager.HoldsLock(txn_id, 50));

        assert(
            transaction->GetState() ==
            TransactionState::COMMITTED
        );
    }


    // ----------------------------------------
    // TEST 6: Abort releases locks
    // ----------------------------------------

    {
        LogManager log_manager(log_path);

        TransactionManager transaction_manager(
            &log_manager,
            &lock_manager
        );

        auto transaction =
            transaction_manager.BeginTransaction();

        TransactionId txn_id =
            transaction->GetTransactionId();

        assert(lock_manager.LockExclusive(txn_id, 60));

        assert(lock_manager.HoldsLock(txn_id, 60));

        assert(transaction_manager.AbortTransaction(txn_id));

        assert(!lock_manager.HoldsLock(txn_id, 60));

        assert(
            transaction->GetState() ==
            TransactionState::ABORTED
        );
    }

    std::filesystem::remove(log_path);

    std::cout << "All LockManager tests passed!\n";

    return 0;
}