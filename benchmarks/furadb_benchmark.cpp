#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

#include "furadb/common/constants.h"
#include "furadb/recovery/log_manager.h"
#include "furadb/storage/disk_manager.h"

namespace {
using Clock = std::chrono::steady_clock;
using Nanoseconds = std::chrono::nanoseconds;

struct Measurement {
    std::string name;
    std::size_t operations{0};
    double seconds{0.0};
    std::vector<double> latency_us;
};

double Percentile(std::vector<double> values, double percentile) {
    if (values.empty()) return 0.0;
    std::sort(values.begin(), values.end());
    const auto index = static_cast<std::size_t>(
        percentile * static_cast<double>(values.size() - 1));
    return values[index];
}

void Print(const Measurement& m) {
    const double throughput = m.seconds > 0.0
        ? static_cast<double>(m.operations) / m.seconds : 0.0;
    const double average = m.latency_us.empty() ? 0.0
        : std::accumulate(m.latency_us.begin(), m.latency_us.end(), 0.0)
          / static_cast<double>(m.latency_us.size());
    std::cout << "\n" << m.name << "\n"
              << "  operations: " << m.operations << "\n"
              << "  elapsed:    " << std::fixed << std::setprecision(3)
              << m.seconds << " s\n"
              << "  throughput: " << std::setprecision(1) << throughput
              << " ops/s\n"
              << "  latency:    avg " << std::setprecision(2) << average
              << " us, p50 " << Percentile(m.latency_us, 0.50)
              << " us, p95 " << Percentile(m.latency_us, 0.95)
              << " us, p99 " << Percentile(m.latency_us, 0.99) << " us\n";
}

template <typename Function>
Measurement RunLatencyBenchmark(const std::string& name,
                                std::size_t iterations,
                                Function&& operation) {
    Measurement result{name, iterations, 0.0, {}};
    result.latency_us.reserve(iterations);
    const auto total_start = Clock::now();
    for (std::size_t i = 0; i < iterations; ++i) {
        const auto start = Clock::now();
        operation(i);
        const auto stop = Clock::now();
        result.latency_us.push_back(
            std::chrono::duration<double, std::micro>(stop - start).count());
    }
    result.seconds = std::chrono::duration<double>(Clock::now() - total_start).count();
    return result;
}

std::size_t ParseIterations(int argc, char** argv) {
    if (argc < 2) return 10000;
    const std::string input(argv[1]);
    std::size_t consumed = 0;
    const auto value = std::stoull(input, &consumed);
    if (consumed != input.size() || value == 0 || value > 1000000) {
        throw std::invalid_argument("iterations must be between 1 and 1000000");
    }
    return static_cast<std::size_t>(value);
}
} // namespace

int main(int argc, char** argv) {
    try {
        const std::size_t iterations = ParseIterations(argc, argv);
        const auto base = std::filesystem::temp_directory_path() / "furadb_benchmark";
        std::filesystem::create_directories(base);
        const auto db_path = base / "pages.db";
        const auto wal_path = base / "benchmark.wal";
        std::filesystem::remove(db_path);
        std::filesystem::remove(wal_path);

        std::cout << "FuraDB microbenchmark\n"
                  << "iterations: " << iterations << "\n"
                  << "page size:  " << furadb::PAGE_SIZE << " bytes\n"
                  << "Note: run multiple times; results depend on storage, OS cache, and build mode.\n";

        {
            furadb::DiskManager disk(db_path.string());
            std::vector<furadb::PageId> pages;
            pages.reserve(iterations);
            std::array<char, furadb::PAGE_SIZE> page{};
            for (std::size_t i = 0; i < iterations; ++i) {
                page[0] = static_cast<char>(i & 0x7F);
                pages.push_back(disk.AllocatePage());
                disk.WritePage(pages.back(), page.data());
            }
            disk.Sync();

            auto writes = RunLatencyBenchmark("DiskManager page writes", iterations,
                [&](std::size_t i) {
                    page[0] = static_cast<char>((i + 1) & 0x7F);
                    disk.WritePage(pages[i], page.data());
                });
            disk.Sync();
            Print(writes);

            auto reads = RunLatencyBenchmark("DiskManager page reads", iterations,
                [&](std::size_t i) { disk.ReadPage(pages[i], page.data()); });
            Print(reads);
        }

        {
            furadb::LogManager log(wal_path);
            auto appends = RunLatencyBenchmark("WAL append (no per-record fsync)", iterations,
                [&](std::size_t i) {
                    furadb::LogRecord record;
                    record.transaction_id = static_cast<furadb::TransactionId>(i + 1);
                    record.type = furadb::LogRecordType::INSERT;
                    record.payload.assign(32, static_cast<char>(i & 0x7F));
                    (void)log.Append(std::move(record));
                });
            Print(appends);

            const auto flush_start = Clock::now();
            log.Flush();
            const auto flush_us = std::chrono::duration<double, std::micro>(
                Clock::now() - flush_start).count();
            std::cout << "\nWAL durability flush\n  elapsed: "
                      << std::fixed << std::setprecision(2) << flush_us << " us\n";

            const auto read_start = Clock::now();
            const auto records = log.ReadAll();
            const auto read_us = std::chrono::duration<double, std::micro>(
                Clock::now() - read_start).count();
            std::cout << "\nWAL sequential read\n  records: " << records.size()
                      << "\n  elapsed: " << read_us << " us\n";
        }

        std::filesystem::remove_all(base);
        std::cout << "\nBenchmark complete. Temporary benchmark files removed.\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Benchmark failed: " << ex.what() << '\n';
        return 1;
    }
}
