#include <cassert>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include <fcntl.h>
#include <unistd.h>

#include "furadb/recovery/log_manager.h"

using namespace furadb;

int main() {

    const std::filesystem::path test_path =
        "test_data/furadb_test.wal";

    std::filesystem::remove_all("test_data");

    {
        LogManager log_manager(test_path);

        LogRecord begin;
        begin.type = LogRecordType::BEGIN;
        begin.transaction_id = 1;

        const LSN begin_lsn = log_manager.Append(begin);

        assert(begin_lsn == 0);

        LogRecord insert;
        insert.type = LogRecordType::INSERT;
        insert.transaction_id = 1;
        insert.page_id = 10;

        const std::string payload = "INSERT USER 101";

        insert.payload.assign(
            payload.begin(),
            payload.end()
        );

        const LSN insert_lsn = log_manager.Append(insert);

        assert(insert_lsn > begin_lsn);

        assert(log_manager.GetLastLSN() == insert_lsn);

        // Appending alone does not make the record durable.
        assert(log_manager.GetDurableLSN() == 0);

        log_manager.FlushUpTo(insert_lsn);

        assert(
            log_manager.GetDurableLSN() == insert_lsn
        );

        const auto records = log_manager.ReadAll();

        assert(records.size() == 2);

        assert(records[0].type == LogRecordType::BEGIN);

        assert(records[1].type == LogRecordType::INSERT);

        assert(records[1].transaction_id == 1);

        assert(records[1].page_id == 10);

        const std::string recovered_payload(
            records[1].payload.begin(),
            records[1].payload.end()
        );

        assert(recovered_payload == payload);
    }

    // Reopen the WAL file and verify persistence.
    {
        LogManager reopened_log(test_path);

        const auto records = reopened_log.ReadAll();

        assert(records.size() == 2);

        assert(records[0].transaction_id == 1);

        assert(records[1].type == LogRecordType::INSERT);
    }

    // Corrupt a byte and verify checksum detection.
    {
        const int fd = ::open(
            test_path.c_str(),
            O_RDWR
        );

        assert(fd >= 0);

        char corrupted = 'X';

        const ssize_t written = ::pwrite(
            fd,
            &corrupted,
            1,
            40 + 40
        );

        assert(written == 1);

        ::close(fd);
    }

    {
        LogManager corrupted_log(test_path);

        bool detected_corruption = false;

        try {
            (void)corrupted_log.ReadAll();
        } catch (const std::runtime_error&) {
            detected_corruption = true;
        }

        assert(detected_corruption);
    }

    std::filesystem::remove_all("test_data");

    std::cout << "All WAL tests passed!\n";

    return 0;
}