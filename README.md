# High-Performance C++ Trading Exchange

A multithreaded trading exchange written in C++, designed to
support concurrent order execution, multiple trading markets,
atomic cross-asset trading and remote client communication.

The project focuses on low-latency execution, concurrency,
efficient data structures and measurable performance through
systematic benchmarking and profiling.

**Project Status:** In active development — Phase 2 of 6

## Table of Contents

- [Overview](#overview)
- [Project Goals](#project-goals)
- [Current Features](#current-features)
- [System Architecture](#system-architecture)
- [Architectural Decisions](#architectural-decisions)
- [Development Roadmap](#development-roadmap)
- [Performance and Benchmarking](#performance-and-benchmarking)
- [Testing and Reliability](#testing-and-reliability)
- [Technologies](#technologies)

---

## Overview

This project implements a trading exchange from the ground up
in C++, with an emphasis on performance, correctness and
scalability.

At its core, the exchange uses a limit order book and matching
engine to match buy and sell orders according to price-time
priority.

The exchange is being extended to support multiple independent
trading markets, concurrent request processing and cross-asset
trading through intermediate markets.

The completed system will allow remote clients to connect
through a JSON-RPC interface to submit orders, cancel orders,
retrieve market information and execute cross-asset trades.

This project is independently designed and implemented as an
exploration of high-performance C++ systems engineering.

## Project Goals

- Build a low-latency, high-throughput matching engine.
- Scale order execution across multiple CPU cores.
- Minimize lock contention and unnecessary shared mutable state.
- Support concurrent execution across independent markets.
- Implement liquidity-aware cross-asset pathfinding.
- Guarantee atomic execution of multi-market trades.
- Support concurrent remote clients through JSON-RPC.
- Identify and eliminate performance bottlenecks through
  profiling and reproducible benchmarks.

## Current Features

The core order book and matching engine have been implemented.

### Implemented

- Limit order submission and cancellation.
- Price-time priority matching.
- Partial and complete order fills.
- FIFO order execution within individual price levels.
- Fixed-point integer representation of prices and quantities.
- Hash-based order indexing for efficient cancellation.
- Mutex-protected order book operations.
- Concurrent order submission.
- Input validation and structured error handling.
- Automated correctness tests.
- Initial performance benchmarks.

### In Development

- Multiple trading pairs and independent order books.
- Exchange-level market registration and request routing.
- Dedicated matching workers.
- Thread-safe request queues.
- Asynchronous request processing.
- Market-local order ID generation.
- Multi-market concurrency and scalability benchmarks.

## System Architecture

The following diagram represents the intended system
architecture. The matching engine is implemented, while the
remaining components are being developed incrementally.

```text
                       Remote Clients
                             |
                      HTTP / JSON-RPC
                             |
                         RPC Server
                             |
                          Exchange
                             |
        +--------------------+--------------------+
        |                    |                    |
   Market Router        PathFinder       TransactionCoordinator
        |                    |                    |
        |              Market Snapshots           |
        |                                         |
   +----+----------+-----------+                  |
   |               |           |                  |
 Queue A         Queue B     Queue C              |
   |               |           |                  |
 Worker A        Worker B    Worker C             |
   |               |           |                  |
 OrderBook A    OrderBook B  OrderBook C           |
 XRP/USD        BTC/USD      ETH/BTC               |
 Mutex A        Mutex B      Mutex C               |
   ^               ^           ^                  |
   |               |           |                  |
   +---------------+-----------+------------------+
             Atomic Multi-Market Execution
```

### Component Responsibilities

| Component | Responsibility |
|---|---|
| OrderBook | Order storage, matching and cancellation. |
| Exchange | Market management and request routing. |
| MatchingWorker | Dedicated execution thread for assigned markets. |
| RequestQueue | Thread-safe asynchronous request transfer. |
| MarketSnapshot | Read-only market depth and liquidity information. |
| PathFinder | Discovery and evaluation of cross-asset trading paths. |
| TransactionCoordinator | Atomic execution across multiple markets. |
| RPCServer | External client communication and request handling. |

## Architectural Decisions

### Efficient Order Book Data Structures

The order book uses ordered price levels containing FIFO
linked lists of orders, combined with a hash-based order index.

This provides:

- Ordered access to the best available bid and ask prices.
- Constant-time insertion into an existing price-level queue.
- Average constant-time order ID lookup.
- Efficient removal of individual orders.
- Deterministic price-time priority matching.

### Fixed-Point Arithmetic

Prices and quantities are represented using 64-bit unsigned
integers with a fixed scaling factor.

This avoids floating-point rounding inconsistencies and
provides deterministic financial calculations.

### Independent Matching Workers

The planned concurrency architecture assigns markets to
dedicated matching workers, each with its own execution thread
and request queue.

Independent markets can execute concurrently without competing
for a global exchange mutex.

Workers may manage multiple markets, allowing the number of
execution threads to be configured independently of the
number of supported trading pairs.

### Asynchronous Request Processing

Requests will be transferred from producer threads to matching
workers through independent Multiple Producer, Single Consumer
(MPSC) queues.

This separates request submission from order execution and
limits synchronization to the relevant worker.

Bounded queues will provide backpressure under heavy load,
preventing uncontrolled memory growth.

### Read-Only Market Routing

Markets will be registered during exchange startup.

Once execution begins, the routing table will remain immutable,
allowing concurrent market lookups without requiring a global
routing mutex.

### Market-Local Order ID Generation

Order identifiers will combine a unique market identifier with
a market-local sequence number.

This design avoids contention on a shared atomic counter and
allows requests to be routed using information encoded directly
within the order identifier.

### Cross-Asset Trading

The exchange will support asset conversions even when no direct
trading market exists.

For example:

```text
XRP -> USD -> BTC -> ETH
```

Available markets will be represented as a graph, with assets
as vertices and trading pairs as edges.

The pathfinding component will evaluate available liquidity,
execution prices and expected output quantities to identify
viable trading paths.

Immutable market snapshots will allow liquidity discovery
without locking every participating order book.

### Atomic Multi-Market Execution

Cross-asset trades may require modifications to multiple
independent order books.

The transaction coordinator will acquire participating market
locks in a deterministic order, revalidate available liquidity
and stage the required modifications before committing them.

The objective is to guarantee that either every leg of a
cross-asset trade succeeds or none of the legs modify exchange
state.

Markets not participating in the transaction can continue
processing requests independently.

### Separation of Networking and Exchange Logic

The exchange core will remain independent of networking
protocols, JSON serialization and external client interfaces.

The RPC server and benchmark programs will use the same
internal exchange interface.

This allows the matching engine to be tested and benchmarked
independently of network overhead.

## Development Roadmap

| Phase | Description | Status |
|---|---|---|
| 1 | Order Book and Matching Engine | Complete |
| 2 | Concurrent Multi-Market Exchange | In Progress |
| 3 | Market Data and Liquidity Discovery | Planned |
| 4 | Atomic Cross-Asset Trading | Planned |
| 5 | Networking and JSON-RPC Server | Planned |
| 6 | Performance Profiling and Optimization | Planned |

### Phase 1 — Order Book and Matching Engine

Implementation of the core matching algorithm, order
management, efficient data structures, synchronization,
correctness tests and initial performance benchmarks.

### Phase 2 — Concurrent Multi-Market Exchange

Implementation of multiple trading markets, dedicated matching
workers, independent request queues, asynchronous execution
and concurrent market routing.

### Phase 3 — Market Data and Liquidity Discovery

Implementation of immutable market snapshots, market graph
representation and liquidity evaluation across multiple
price levels.

### Phase 4 — Atomic Cross-Asset Trading

Implementation of graph-based trading path discovery,
execution planning and atomic multi-market transaction
coordination.

### Phase 5 — Networking and JSON-RPC Server

Implementation of a multithreaded server and terminal-based
client supporting concurrent remote exchange requests.

### Phase 6 — Performance Profiling and Optimization

Systematic identification and optimization of bottlenecks
related to synchronization, memory allocation, CPU cache
behaviour and request processing.

Detailed implementation tasks are available in [TODO.md](TODO.md).

## Performance and Benchmarking

Performance is a primary engineering objective throughout
development.

The benchmark suite is designed to evaluate both matching
engine performance and overall system scalability.

### Performance Metrics

| Metric | Purpose |
|---|---|
| Order throughput | Measure completed orders per second. |
| Matching latency | Measure time spent executing orders. |
| Queue latency | Measure time spent waiting for execution. |
| End-to-end latency | Measure total request completion time. |
| Tail latency | Evaluate p95, p99 and p99.9 execution times. |
| Multicore scalability | Evaluate throughput across workers and CPU cores. |
| Lock contention | Identify synchronization bottlenecks. |
| CPU cache behaviour | Identify inefficient memory access patterns. |
| Memory allocation | Identify allocation overhead in critical paths. |

### Optimization Methodology

Performance optimizations will follow a measurement-driven
approach:

1. Establish a reproducible performance baseline.
2. Profile the implementation.
3. Identify measurable bottlenecks.
4. Implement targeted optimizations.
5. Benchmark the optimized implementation.
6. Verify correctness and concurrency safety.
7. Document performance improvements and trade-offs.

Potential optimization areas include memory pools,
cache-friendly data structures, false sharing prevention,
lock-free queues, CPU thread affinity and allocation-free
execution paths.

Optimizations will only be introduced when profiling
demonstrates a meaningful opportunity for improvement.

### Benchmark Results

Initial matching engine benchmarks have been implemented.

Detailed performance results, hardware specifications,
workload characteristics and before-and-after comparisons
will be published as development progresses.

## Testing and Reliability

Correctness and concurrency safety are fundamental
requirements of the exchange.

The testing strategy includes:

- Automated unit tests.
- Integration tests.
- Concurrent order submission tests.
- Order book consistency validation.
- Market isolation tests.
- Atomic transaction validation.
- Deadlock prevention tests.
- Stress testing under sustained workloads.

Memory safety and concurrency will be evaluated using:

- **ThreadSanitizer** — data race detection.
- **AddressSanitizer** — memory safety validation.
- **UndefinedBehaviorSanitizer** — undefined behaviour detection.

Testing and benchmarking are performed throughout development
rather than being deferred until the final implementation.

## Technologies

| Category | Technologies and Concepts |
|---|---|
| Language | C++ |
| Platform | Linux |
| Build System | CMake |
| Concurrency | Threads, mutexes, condition variables, futures and promises |
| Data Structures | Ordered maps, hash maps, linked lists, queues and graphs |
| Memory Management | RAII, smart pointers and deterministic resource ownership |
| Networking (Planned) | TCP/IP, HTTP, JSON-RPC |
| Networking Libraries (Proposed) | Boost.Asio, Boost.Beast |
| Profiling | Linux perf |
| Diagnostics | GDB, ThreadSanitizer, AddressSanitizer, UndefinedBehaviorSanitizer |
| Version Control | Git, GitHub |

---

## Engineering Philosophy

The objective of this project is not simply to implement a
functional trading exchange, but to demonstrate the ability
to design, implement, test and optimize a concurrent C++
system with meaningful performance and correctness
requirements.

Architectural decisions are guided by correctness, measurable
performance, maintainability and scalability rather than
complexity for its own sake.
