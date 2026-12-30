# FuraDB


<p align="center">
  <img src="assets/furadb-hero.svg" alt="FuraDB animated purple flame logo and database operation flow simulation" width="100%">
</p>
**An experimental relational database engine built from scratch in C++20.**

FuraDB is a hands-on implementation of database internals: page-oriented storage, buffer management, B+ tree indexing, a small SQL front end, query execution, write-ahead logging, transaction and concurrency components, recovery prototypes, query optimization, WAL replication experiments, and microbenchmarks.

> **Project status: Experimental / educational.** FuraDB is a learning and systems-engineering project, not a production-ready database. Some subsystems are prototypes and are not yet fully integrated into one end-to-end durability and concurrency contract. Do not use it to store important or irreplaceable data.

---


> The animated hero is a visual simulation of a query moving through database components. It is not connected to a running FuraDB process and does not display live metrics.

## Contents

- [Highlights](#highlights)
- [Architecture](#architecture)
- [Feature status](#feature-status)
- [Build](#build)
- [Run](#run)
- [SQL example](#sql-example)
- [Benchmarks](#benchmarks)
- [Project layout](#project-layout)
- [Known limitations](#known-limitations)
- [Roadmap](#roadmap)
- [Contributing](#contributing)
- [License](#license)

## Highlights

- **C++20** implementation with CMake and Ninja.
- **Page-oriented storage** with a 4 KiB page size.
- **Buffer pool** with page pinning, dirty-page tracking, and LRU-style replacement.
- **Slotted-page and table storage** foundations for record management.
- **B+ tree index** implementation for integer keys and record identifiers.
- **SQL lexer and parser** for a deliberately small SQL subset.
- **Query execution** for supported `CREATE TABLE`, `INSERT`, `SELECT`, and `DELETE` statements.
- **Rule-based query optimization** with projection resolution and predicate simplification.
- **WAL, transaction, locking, MVCC, and recovery prototypes** for exploring database correctness mechanisms.
- **WAL replication prototype** and benchmark targets.

## Architecture

The diagram below shows the major components and their intended relationships. It is a conceptual architecture diagram, not a claim that every subsystem is fully integrated or production-ready.

```mermaid
flowchart TB
    Client["SQL input / CLI"]
    Parser["Lexer and SQL Parser"]
    Optimizer["Rule-based Query Optimizer"]
    Executor["Query Execution Engine"]
    Catalog["Catalog and Schema Metadata"]
    Heap["Table Heap / Record Storage"]
    Index["B+ Tree Index"]
    BPM["Buffer Pool Manager"]
    Disk["Disk Manager"]
    Files[("Database Files")]

    Txn["Transaction Manager"]
    Locks["Lock Manager"]
    MVCC["MVCC Prototype"]
    WAL["Write-Ahead Log Manager"]
    Recovery["Recovery and Checkpointing"]
    Repl["WAL Replication Prototype"]
    Bench["Benchmark Suite"]

    Client --> Parser
    Parser --> Optimizer
    Optimizer --> Executor
    Executor --> Catalog
    Executor --> Heap
    Executor --> Index
    Heap --> BPM
    Index --> BPM
    BPM --> Disk
    Disk --> Files

    Executor -. transaction coordination .-> Txn
    Txn --> Locks
    Txn -. logging integration / prototype .-> WAL
    MVCC -. separate concurrency prototype .-> Txn
    WAL --> Recovery
    WAL --> Repl
    Bench -. measures selected components .-> Disk
    Bench -. measures selected components .-> WAL
```

### High-level query path

1. SQL text is tokenized by the lexer.
2. The parser builds a statement representation.
3. The optimizer resolves projected columns and compiles/simplifies supported predicates.
4. The execution engine performs the supported operation.
5. Table and index components access pages through the buffer pool.
6. The disk manager reads and writes database pages.

## Feature status

| Area | Current implementation | Status / scope |
|---|---|---|
| Language and build | C++20, CMake | Implemented |
| Disk storage | Fixed-size page I/O | Foundational implementation |
| Buffer pool | Page cache, pin counts, dirty tracking, LRU-style eviction | Foundational implementation |
| Record storage | Slotted-page and table-heap foundations | Experimental; persistence/catalog discovery needs further work |
| Indexing | B+ tree with integer keys and RID values | Experimental; deletion and concurrent structural changes need further validation |
| SQL front end | Lexer, AST, recursive-descent parser | Limited SQL subset |
| Query execution | `CREATE TABLE`, `INSERT`, `SELECT`, `DELETE` | Limited execution engine |
| Query optimization | Projection resolution, compiled predicates, constant simplification | Rule-based; table scans only |
| WAL | Append, flush, read, checksummed records | Foundational; not all storage mutations are fully WAL-integrated |
| Transactions | Transaction state and WAL coordination | Prototype; rollback/recovery integration is incomplete |
| Locking | Shared/exclusive locks and Wait-Die prevention | Prototype; not a complete concurrency-control implementation |
| MVCC | In-memory versioning prototype | Experimental and separate from the SQL storage path |
| Recovery | Redo/undo and checkpoint foundations | Experimental; not a complete ARIES implementation |
| Replication | In-process WAL replication prototype | No network transport, consensus, or automatic failover |
| Benchmarks | Disk and WAL microbenchmarks | Microbenchmarks, not end-to-end workload results |

## Build

### Requirements

- Linux or WSL2 (Ubuntu recommended)
- C++20-compatible compiler (GCC or Clang)
- CMake 3.20+
- Ninja
- POSIX file APIs are used by the current storage implementation

On Ubuntu / WSL2:

```bash
sudo apt update
sudo apt install -y build-essential cmake ninja-build git
```

### Debug build and tests

Use Debug for correctness testing. Some older tests use standard `assert()`, which is disabled when `NDEBUG` is defined in Release builds.

```bash
git clone <YOUR_PUBLIC_REPOSITORY_URL>
cd FuraDB

cmake -S . -B build-debug -G Ninja \
  -DBUILD_TESTING=ON \
  -DFURADB_BUILD_BENCHMARKS=ON \
  -DCMAKE_BUILD_TYPE=Debug

cmake --build build-debug -j2
ctest --test-dir build-debug --output-on-failure
```

### Release build

```bash
cmake -S . -B build -G Ninja \
  -DBUILD_TESTING=ON \
  -DFURADB_BUILD_BENCHMARKS=ON \
  -DCMAKE_BUILD_TYPE=Release

cmake --build build -j2
```

Run correctness tests from the Debug build so assertion-based checks remain active:

```bash
ctest --test-dir build-debug --output-on-failure
```

## Run

The repository's current executable and command-line interface may evolve. If the main target is built as `furadb`, start it with:

```bash
./build/furadb
```

If the executable expects SQL through standard input, an example invocation is:

```bash
printf "CREATE TABLE users (id INT, name VARCHAR(100));\n" \
       "INSERT INTO users VALUES (1, 'Ada');\n" \
       "SELECT * FROM users;\n" | ./build/furadb
```

Check the current `src/main.cpp` and `--help` output for the exact invocation supported by the checked-out revision.

## SQL example

The parser and execution engine currently target a small SQL subset. A representative sequence is:

```sql
CREATE TABLE users (
    id INT,
    name VARCHAR(100)
);

INSERT INTO users VALUES (1, 'Ada');
INSERT INTO users VALUES (2, 'Grace');

SELECT * FROM users;

SELECT name
FROM users
WHERE id = 2;

DELETE FROM users
WHERE id = 1;
```

Supported syntax is intentionally limited. The current implementation does not claim full SQL compatibility. Features such as joins, `UPDATE`, `ORDER BY`, `NULL` semantics, aliases, and a complete type system are outside the current scope.

## Benchmarks

FuraDB includes microbenchmarks for selected storage and WAL operations. These are useful for comparing revisions on the same machine, but they are not a substitute for an end-to-end database workload benchmark.

### Previously reported smoke-run measurements

A prior 1,000-iteration smoke run reported the following approximate figures:

| Operation | Reported throughput |
|---|---:|
| Disk page writes | ~237,742 operations/sec |
| Disk page reads | ~848,592 operations/sec |
| WAL append | ~676,117 operations/sec |

**Benchmark caveat:** These numbers are historical smoke-run figures, not a reproducible performance claim. The CPU, storage device, filesystem, kernel, compiler version, build flags, cache state, page size, exact benchmark implementation, and run-to-run variance were not captured alongside the results. Disk measurements can be heavily affected by the operating-system page cache. Re-run the benchmarks on the target machine and replace this table with fully documented results before treating the numbers as release benchmarks.

### Run the benchmarks

Build with the benchmark option enabled:

```bash
cmake -S . -B build -G Ninja \
  -DBUILD_TESTING=ON \
  -DFURADB_BUILD_BENCHMARKS=ON \
  -DCMAKE_BUILD_TYPE=Release

cmake --build build -j2
```

Run the benchmark executable (the current target is expected to be `furadb_benchmark`):

```bash
./build/furadb_benchmark
```

Pass an iteration count if supported by the benchmark target:

```bash
./build/furadb_benchmark 50000
```

### How to publish reproducible results

For each benchmark run, record:

- CPU model and core count
- RAM
- Storage device and filesystem
- OS and kernel version
- Compiler and version
- CMake build type and compiler flags
- Iteration count and warm-up policy
- Whether reads are cold-cache or warm-cache
- Number of repetitions and variance
- Whether WAL flushes include `fsync`

Report latency percentiles (p50, p95, p99) alongside throughput when available. Compare equivalent workloads and avoid comparing cached reads with durable writes as if they measured the same thing.

## Project layout

```text
FuraDB/
├── include/
│   └── furadb/
│       ├── common/
│       ├── storage/
│       ├── buffer/
│       ├── index/
│       ├── catalog/
│       ├── parser/
│       ├── execution/
│       ├── transaction/
│       ├── concurrency/
│       ├── recovery/
│       └── replication/
├── src/
│   ├── storage/
│   ├── buffer/
│   ├── index/
│   ├── parser/
│   ├── execution/
│   ├── transaction/
│   ├── concurrency/
│   ├── recovery/
│   ├── optimizer/
│   └── replication/
├── tests/
├── benchmarks/
├── CMakeLists.txt
└── README.md
```

The exact directory contents may vary by revision; consult the source tree for the authoritative layout.

## Known limitations

FuraDB is actively experimental. Important limitations include:

- The catalog and some table metadata are not yet fully persistent.
- Table-page discovery across process restarts needs completion.
- Buffer-pool page access and dirty-page flushing need stronger concurrency guarantees.
- B+ tree deletion, internal-node stress cases, and concurrent structural changes need more validation.
- WAL is not yet integrated with every page mutation and flush path.
- Transaction rollback and crash recovery are not yet a complete, end-to-end correctness protocol.
- The MVCC implementation is a prototype and is not fully integrated with SQL execution.
- The optimizer is rule-based and currently uses table scans; it is not cost-based and does not select B+ tree access paths.
- Replication is an in-process WAL prototype, not a networked replicated database.
- There is no consensus protocol, leader election, or automatic failover.
- The SQL implementation is a subset, not a standards-compliant SQL engine.

These limitations are documented to make the project's current scope clear. Contributions and testing in these areas are welcome.

## Roadmap

- [ ] Persistent catalog and schema metadata
- [ ] End-to-end WAL integration with page writes
- [ ] Correct transaction rollback and recovery
- [ ] Stronger MVCC conflict detection and garbage collection
- [ ] Concurrent-safe buffer pool and B+ tree operations
- [ ] Index-aware and cost-based query optimization
- [ ] Network transport for replication
- [ ] Consensus, leader election, and safe failover
- [ ] Reproducible, concurrent workload benchmarks
- [ ] Broader compiler, sanitizer, and platform testing

## Contributing

Contributions, bug reports, design discussions, and test cases are welcome.

Before opening a pull request:

1. Build the project in Debug mode.
2. Run the complete test suite.
3. Add tests for behavior changes.
4. Keep changes focused and document known limitations.
5. Do not describe an experimental subsystem as production-ready without correctness evidence.

Please open an issue before making large architectural changes so the design can be discussed first.

## License

Add the project's chosen license here and include the corresponding `LICENSE` file in the repository. If this repository uses MIT, replace this paragraph with the standard MIT license notice and copyright holder.
