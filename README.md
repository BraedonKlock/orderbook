# High-Performance C++ Trading Exchange

A concurrent, multi-market trading exchange written in C++20, featuring a price-time priority matching engine, dedicated market execution threads and asynchronous request processing.

The project explores high-performance C++ systems engineering through efficient data structures, thread ownership, synchronization, resource management and reproducible performance benchmarking.

## Table of Contents

- [Overview](#overview)
- [Features](#features)
- [System Architecture](#system-architecture)
- [Architectural Decisions](#architectural-decisions)
- [Performance and Benchmarking](#performance-and-benchmarking)
- [Testing and Reliability](#testing-and-reliability)
- [Technologies](#technologies)
- [Future Extensions](#future-extensions)

## Overview

The exchange implements independent limit order books for multiple trading pairs. Orders are matched according to price-time priority, with each market executing on its own dedicated matching thread.

Multiple producer threads can submit requests concurrently. Requests are routed to the appropriate market and processed asynchronously, allowing independent markets to execute in parallel without a global exchange mutex.

## Features

- Limit order submission and cancellation.
- Price-time priority matching with partial and complete fills.
- FIFO order execution within individual price levels.
- Fixed-point integer representation of prices and quantities.
- Hash-based order indexing for efficient cancellation.
- Multiple independent trading markets.
- Exchange-level market registration and request routing.
- One dedicated matching thread per market.
- Thread-safe multiple-producer, single-consumer request queues.
- Asynchronous request submission and processing.
- Exchange-wide unique order identifiers generated independently by each market.
- Cooperative thread cancellation and worker lifecycle management.
- Input validation and structured error handling.
- Automated correctness testing using Google Test.
- Performance benchmarking using Google Benchmark.

## System Architecture

```text
          Concurrent Request Producers
              |        |        |
              +--------+--------+
                       |
                    Exchange
                 Request Routing
                       |
       +---------------+---------------+
       |               |               |
 MatchingWorker  MatchingWorker  MatchingWorker
       |               |               |
  RequestQueue    RequestQueue    RequestQueue
  Mutex + CV      Mutex + CV      Mutex + CV
       |               |               |
 Matching Thread Matching Thread Matching Thread
       |               |               |
   OrderBook       OrderBook       OrderBook
    XRP/USD         BTC/USD         ETH/BTC
```

Each MatchingWorker owns its request queue, execution thread and order book. Producers share access to the queue, while the order book is accessed exclusively by its matching thread.

### Component Responsibilities

| Component | Responsibility |
|---|---|
| `Exchange` | Market registration, request routing and worker lifecycle management. |
| `MatchingWorker` | Dedicated execution thread and exclusive order book ownership. |
| `RequestQueue` | Synchronized request insertion, blocking retrieval and worker notification. |
| `OrderBook` | Order storage, matching, cancellation and order ID generation. |
| `Request` | Type-safe representation of supported exchange operations. |

### Request Lifecycle

1. A producer submits a request to the Exchange.
2. The Exchange identifies the target market and locates its MatchingWorker.
3. The request is inserted into the worker's thread-safe queue.
4. The matching thread wakes and retrieves the next request.
5. The worker executes the corresponding order book operation outside the queue's critical section.

Request submission returns an acceptance status. Acceptance indicates that a request has been successfully submitted, rather than confirming that execution has completed.

## Architectural Decisions

### Efficient Order Book Data Structures

Ordered maps maintain bid and ask price levels, with FIFO linked lists storing orders at each price. A hash-based order index stores order locations for efficient cancellation.

- Best bid and ask access through ordered price levels.
- Constant-time insertion into an existing price-level list after locating the level.
- Average constant-time order ID lookup.
- Constant-time removal from a price-level list using a stored iterator.
- Deterministic price-time priority matching.

Price-level lookup, insertion and removal may additionally require logarithmic map operations.

### Fixed-Point Arithmetic

Prices and quantities use 64-bit unsigned integers with a fixed scaling factor of 100,000,000. This avoids floating-point representation errors in stored prices and quantities and supports deterministic comparisons.

### Exclusive Order Book Ownership

Each market has exactly one matching worker and one execution thread. All order book mutations are serialized through that market's request queue.

This eliminates the need for internal order book mutexes and prevents independent markets from competing for a global execution lock. Synchronization is confined to shared resources such as request queues.

The design prioritizes market isolation and straightforward concurrency semantics. A dedicated thread per market also introduces scheduling and resource overhead as the number of markets grows, which is an important scalability consideration.

### Asynchronous Request Processing

Each worker uses a multiple-producer, single-consumer (MPSC) queue protected by a mutex and condition variable.

Producer threads acquire the queue mutex while inserting requests. The matching thread blocks when the queue is empty, releasing the mutex while waiting rather than busy-spinning.

The worker releases the queue mutex before executing an order, allowing producers to continue submitting requests during matching.

### Read-Only Market Routing

Markets are registered before request processing begins. The routing tables remain unchanged during execution, allowing concurrent market lookups without a global routing mutex.

### Market-Local Order ID Generation

Order identifiers combine a unique 16-bit market identifier with a 48-bit market-local sequence number.

```text
| Market ID (16 bits) | Order Sequence (48 bits) |
```

This provides exchange-wide uniqueness within the exchange instance without a shared atomic order counter. The market identifier can be extracted directly from an order ID to route cancellation requests.

### Cooperative Thread Shutdown

Matching workers use C++20 `std::jthread` and `std::stop_token` for cooperative cancellation.

Stop-token-aware condition variable waits allow idle workers to wake during shutdown. Worker threads are joined before their associated resources are destroyed.

## Performance and Benchmarking

Performance is a primary engineering objective. Benchmarking evaluates both individual matching engine performance and the scalability of the concurrent multi-market architecture.

### Performance Metrics

| Metric | Purpose | Status |
|---|---|---|
| Mixed order book throughput | Measure insertion, matching and cancellation performance. | Measured |
| Matching throughput | Measure executed trades per second. | Measured |
| Matching latency | Measure time spent executing an individual crossing order. | Measured |
| Tail matching latency | Evaluate P95, P99 and P99.9 matching latency. | Measured |
| Multicore scalability | Measure request submission throughput across independent markets. | Measured |
| Completed asynchronous request throughput | Measure successfully executed asynchronous requests per second. | Planned |
| Queue latency | Measure time between request submission and execution. | Planned |
| End-to-end latency | Measure total request completion time. | Planned |
| Lock contention | Identify synchronization bottlenecks. | Planned |
| CPU cache behaviour | Identify inefficient memory access patterns. | Planned |
| Memory allocation | Identify allocation overhead in critical paths. | Planned |

### Benchmark Results

Benchmarks were run on December 29, 2026, using Google Benchmark and a release build on Linux. Results are the means of five repetitions.

The benchmark host reported 22 logical CPUs at 4,800 MHz and 24 MiB of L3 cache.

#### Order Book and Matching Performance

| Metric | Result |
|---|---:|
| Mixed order book throughput | 24.68 million operations/s |
| Mixed workload matching throughput | 6.17 million trades/s |
| Dedicated matching throughput | 11.83 million trades/s |
| P50 matching latency | 82.6 ns |
| P95 matching latency | 106.6 ns |
| P99 matching latency | 207.8 ns |
| P99.9 matching latency | 305.4 ns |

#### Multi-Market Scalability

| Active Markets | Request Submission Throughput | Speedup |
|---:|---:|---:|
| 1 | 3.11 million requests/s | 1.00x |
| 2 | 5.40 million requests/s | 1.73x |
| 4 | 9.64 million requests/s | 3.10x |
| 8 | 14.37 million requests/s | 4.62x |

Increasing the number of active markets from one to eight increased measured request submission throughput by approximately 362%.

#### Benchmark Repeatability

| Benchmark | Coefficient of Variation |
|---|---:|
| Mixed order book throughput | 0.33% |
| Dedicated matching throughput | 0.89% |
| Single-market request throughput | 2.58% |
| Two-market request throughput | 8.45% |
| Four-market request throughput | 5.92% |
| Eight-market request throughput | 5.34% |

#### Benchmark Methodology

- **Mixed workload:** One million operations per iteration, consisting of 50% resting order insertions, 25% crossing order submissions and 25% cancellations. Prices cycle through 1,000 possible price levels, but the book returns to an empty state after each four-operation sequence.

- **Dedicated matching:** One million crossing orders against preloaded liquidity at a single price level. Liquidity creation is excluded from timing.

- **Matching latency:** Individual crossing order execution times, excluding request routing, queueing and networking. Reported percentiles are means of the per-run percentiles.

- **Multi-market workload:** One million alternating buy and sell submissions distributed across independent markets, including request routing, queue synchronization and worker shutdown. Throughput counts accepted submissions; completed execution is not independently verified.

These results represent synthetic, in-memory workloads rather than production exchange or network-level performance. CPU frequency scaling was enabled during testing, which may introduce measurement variability.

#### Reproducing the Benchmarks

Build the benchmark executable:

```bash
cmake --build build-release --target orderbook_benchmarks -j$(nproc)
```

Run five benchmark repetitions and report aggregate results:

```bash
./build-release/orderbook_benchmarks \
    --benchmark_repetitions=5 \
    --benchmark_report_aggregates_only=true
```

## Testing and Reliability

The project uses Google Test to validate order book correctness, market registration, request routing and concurrent request submission.

The implemented test suite covers:

- Order submission and input validation.
- Order matching and partial fills.
- Price-time priority.
- FIFO execution within individual price levels.
- Order cancellation.
- Order index and price-level consistency.
- Market registration and validation.
- Exchange-wide order identifier uniqueness.
- Request routing across independent markets.
- Concurrent request submission by multiple producer threads.

All 32 tests passed during the current development phase.

Additional testing objectives include:

- Verification of completed asynchronous request execution.
- Pending-request drainage during worker shutdown.
- Stress testing under sustained workloads.
- Extended concurrency and memory safety testing.

Diagnostic and profiling tools applicable to the project include:

| Tool | Purpose |
|---|---|
| ThreadSanitizer | Detect data races. |
| AddressSanitizer | Detect memory safety violations. |
| UndefinedBehaviorSanitizer | Detect undefined behaviour. |
| GDB | Debug execution and inspect program state. |
| Linux perf | Profile CPU activity and performance bottlenecks. |

Correctness and concurrency safety must be maintained throughout performance optimization.

## Technologies

| Category | Technologies and Concepts |
|---|---|
| Language | C++20 |
| Platform | Linux |
| Build System | CMake |
| Unit Testing | Google Test |
| Benchmarking | Google Benchmark |
| Concurrency | `std::jthread`, stop tokens, mutexes, condition variables, MPSC queues |
| Data Structures | Ordered maps, hash maps, linked lists, FIFO queues |
| Resource Management | RAII, move semantics, exclusive thread ownership |
| Request Representation | `std::variant`, `std::optional` |
| Version Control | Git, GitHub |

## Future Extensions

The concurrent multi-market exchange is a standalone project. Future development focuses on execution result delivery, performance optimization and optional extensions to the core exchange.

| Phase | Scope | Status |
|---|---|---|
| 1 | Order Book and Matching Engine | Complete |
| 2 | Concurrent Multi-Market Exchange | Complete |
| — | Core Performance Benchmarks | Complete |
| — | Asynchronous Execution Results | Planned |
| — | Extended Benchmarking and Optimization | Planned |
| 3 | Networking and JSON-RPC | Future extension |
| 4 | Cross-Asset Bridging | Future extension |

### Asynchronous Execution Results

Introduce a mechanism for returning completed execution results to request producers.

This will enable callers to distinguish between successful request submission and successful order execution, while supporting accurate measurement of completed asynchronous request throughput and end-to-end latency.

### Extended Benchmarking and Optimization

Expand the benchmark suite to evaluate:

- Sustained workloads with populated order books.
- Randomized order prices and quantities.
- Multiple simultaneous price levels.
- Variable order book depth.
- Completed asynchronous request throughput.
- Queue and end-to-end latency.
- Lock contention and memory allocation overhead.
- CPU cache efficiency.

Performance profiling will guide subsequent optimizations, with benchmark results used to quantify improvements.

### Networking and JSON-RPC

Expose the exchange through an HTTP JSON-RPC interface supporting concurrent remote clients and terminal-based request submission. Networking will remain separate from the exchange core so that matching performance can be measured independently.

### Cross-Asset Bridging

Introduce liquidity-aware pathfinding across intermediate markets when a direct trading pair is unavailable.

```text
XRP -> USD -> BTC -> ETH
```

This extension would require market snapshots, liquidity evaluation, execution planning and atomic coordination across participating order books. The concurrency model would be revisited to preserve correctness during multi-market transactions.

---

## Engineering Philosophy

The objective is to demonstrate the ability to design, implement, test and optimize a concurrent C++ system with meaningful performance and correctness requirements.
