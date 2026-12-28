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
- Asynchronous request processing and execution results.
- Exchange-wide unique order identifiers generated independently by each market.
- Cooperative thread cancellation and graceful shutdown.
- Input validation and structured error handling.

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
6. The execution result is made available to the caller.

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

Producer threads acquire the queue mutex only while inserting requests. The matching thread blocks when the queue is empty, releasing the mutex while waiting rather than busy-spinning.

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

Stop-token-aware condition variable waits allow idle workers to wake during shutdown. Request processing is drained after submissions have stopped, and worker threads are joined before their associated resources are destroyed.

## Performance and Benchmarking

Performance is a primary engineering objective. Benchmarking evaluates both individual matching engine performance and the scalability of the concurrent multi-market architecture.

### Performance Metrics

| Metric | Purpose |
|---|---|
| Completed order throughput | Measure executed orders per second rather than queue insertion rate alone. |
| Matching latency | Measure time spent executing an order book operation. |
| Queue latency | Measure time between request submission and execution. |
| End-to-end latency | Measure total request completion time. |
| Tail latency | Evaluate p95, p99 and p99.9 request latency. |
| Multicore scalability | Measure throughput as producer and active market counts increase. |
| Lock contention | Identify synchronization bottlenecks. |
| CPU cache behaviour | Identify inefficient memory access patterns. |
| Memory allocation | Identify allocation overhead in critical paths. |


### Benchmark Results

Coming soon

## Testing and Reliability

The testing strategy focuses on both matching correctness and concurrency safety:

- Order submission, cancellation and input validation.
- Price-time priority and partial fill correctness.
- Order index and price-level consistency.
- Concurrent request submission to the same market.
- Parallel execution across independent markets.
- Order identifier uniqueness and cancellation routing.
- Worker shutdown and pending-request drainage.
- Stress testing under sustained workloads.

Diagnostic tools include:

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
| Concurrency | `std::jthread`, stop tokens, mutexes, condition variables, MPSC queues |
| Data Structures | Ordered maps, hash maps, linked lists, FIFO queues |
| Resource Management | RAII, move semantics, exclusive thread ownership |
| Request Representation | `std::variant`, `std::optional` |
| Diagnostics and Profiling | GDB, sanitizers, Linux perf |
| Version Control | Git, GitHub |

## Future Extensions

The concurrent multi-market exchange is a standalone project. The following extensions are optional future development rather than requirements for completing the core system.

| Phase | Scope | Status |
|---|---|---|
| 1 | Order Book and Matching Engine | Complete |
| 2 | Concurrent Multi-Market Exchange | Complete |
| — | Benchmarks | Ongoing |
| 3 | Networking and JSON-RPC | Future extension |
| 4 | Cross-Asset Bridging | Future extension |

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
