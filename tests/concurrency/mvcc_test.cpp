#include <cassert>
#include <iostream>

#include "furadb/concurrency/mvcc_manager.h"

using namespace furadb;

int main() {

    MVCCManager mvcc;

    // ------------------------------------
    // TEST 1: Initial insertion
    // ------------------------------------

    auto txn1 = mvcc.BeginTransaction();

    assert(mvcc.Insert(
        txn1->transaction_id,
        "account_1",
        "1000"
    ));

    assert(mvcc.CommitTransaction(txn1->transaction_id));


    // ------------------------------------
    // TEST 2: Snapshot visibility
    // ------------------------------------

    auto reader = mvcc.BeginTransaction();

    auto writer = mvcc.BeginTransaction();

    assert(mvcc.Update(
        writer->transaction_id,
        "account_1",
        "500"
    ));

    // Writer has not committed.
    // Reader must continue seeing the previous committed value.

    auto value = mvcc.Read(
        reader->transaction_id,
        "account_1"
    );

    assert(value.has_value());
    assert(*value == "1000");

    assert(mvcc.CommitTransaction(writer->transaction_id));

    // Reader's snapshot has not changed.
    value = mvcc.Read(
        reader->transaction_id,
        "account_1"
    );

    assert(value.has_value());
    assert(*value == "1000");

    assert(mvcc.CommitTransaction(reader->transaction_id));


    // ------------------------------------
    // TEST 3: New transaction sees latest
    // version
    // ------------------------------------

    auto reader2 = mvcc.BeginTransaction();

    value = mvcc.Read(
        reader2->transaction_id,
        "account_1"
    );

    assert(value.has_value());
    assert(*value == "500");

    assert(mvcc.CommitTransaction(reader2->transaction_id));


    // ------------------------------------
    // TEST 4: Write-write conflict
    // ------------------------------------

    auto txn_a = mvcc.BeginTransaction();

    auto txn_b = mvcc.BeginTransaction();

    assert(mvcc.Update(
        txn_a->transaction_id,
        "account_1",
        "700"
    ));

    // T1 commits a version newer than T2's snapshot.
    assert(mvcc.CommitTransaction(txn_a->transaction_id));

    // T2 must not overwrite that newer version.
    assert(!mvcc.Update(
        txn_b->transaction_id,
        "account_1",
        "900"
    ));

    assert(mvcc.AbortTransaction(txn_b->transaction_id));


    // ------------------------------------
    // TEST 5: Delete
    // ------------------------------------

    auto delete_txn = mvcc.BeginTransaction();

    assert(mvcc.Delete(
        delete_txn->transaction_id,
        "account_1"
    ));

    assert(mvcc.CommitTransaction(delete_txn->transaction_id));

    auto reader3 = mvcc.BeginTransaction();

    value = mvcc.Read(
        reader3->transaction_id,
        "account_1"
    );

    assert(!value.has_value());

    assert(mvcc.CommitTransaction(reader3->transaction_id));


    // ------------------------------------
    // TEST 6: Aborted changes are invisible
    // ------------------------------------

    auto abort_txn = mvcc.BeginTransaction();

    assert(mvcc.Insert(
        abort_txn->transaction_id,
        "account_2",
        "2500"
    ));

    assert(mvcc.AbortTransaction(abort_txn->transaction_id));

    auto reader4 = mvcc.BeginTransaction();

    value = mvcc.Read(
        reader4->transaction_id,
        "account_2"
    );

    assert(!value.has_value());

    assert(mvcc.CommitTransaction(reader4->transaction_id));


    std::cout << "All MVCC tests passed!\n";

    return 0;
}