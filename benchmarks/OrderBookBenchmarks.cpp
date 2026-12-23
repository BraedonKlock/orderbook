#include "OrderBook.h"
#include "Side.h"

#include <benchmark/benchmark.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <numeric>
#include <stdexcept>
#include <thread>
#include <vector>

namespace {

using exchange::OrderBook;
using exchange::Side;

using Clock = std::chrono::steady_clock;

constexpr std::uint64_t ORDER_COUNT{1000000};
constexpr std::uint64_t PRICE_LEVELS{1000};

// ---------------------------------------------------------
// 1. Order insertion throughput
//
// Measures:
//   Nonmatching buy order insertions per second.
//
// Workload:
//   1,000,000 orders across 1,000 price levels.
//
// Excludes:
//   OrderBook construction and destruction.
// ---------------------------------------------------------

static void BM_OrderThroughput(benchmark::State& state)
{
    for (auto _ : state)
    {
        state.PauseTiming();

        {
            OrderBook book{};

            state.ResumeTiming();

            for (std::uint64_t i{0}; i < ORDER_COUNT; ++i)
            {
                const auto price{
                    100000 + (i % PRICE_LEVELS)
                };

                auto result{
                    book.addOrder(Side::Buy, price, 1)
                };

                benchmark::DoNotOptimize(result);
            }

            state.PauseTiming();
        }
    }

    state.SetItemsProcessed(state.iterations() * ORDER_COUNT);
}

BENCHMARK(BM_OrderThroughput)
    ->UseRealTime()
    ->Unit(benchmark::kMillisecond);

// ---------------------------------------------------------
// 2. Concurrent insertion throughput
//
// Measures:
//   Combined order insertions per second.
//
// Workload:
//   1,000,000 total orders across 1,000 price levels.
//   Tests 1, 2, 4, and 8 producer threads.
//
// Excludes:
//   OrderBook construction and destruction.
//   Worker thread creation.
//
// Includes:
//   Worker wake-up, synchronized order submissions,
//   and thread completion.
// ---------------------------------------------------------

static void BM_ConcurrentThroughput(benchmark::State& state)
{
    const auto threadCount{
        static_cast<int>(state.range(0))
    };

    const auto ordersPerThread{
        ORDER_COUNT / static_cast<std::uint64_t>(threadCount)
    };

    for (auto _ : state)
    {
        state.PauseTiming();

        {
            OrderBook book{};

            std::vector<std::thread> threads{};
            threads.reserve(threadCount);

            std::mutex startMutex{};
            std::condition_variable startCondition{};

            bool start{false};
            int readyCount{0};

            for (int i{0}; i < threadCount; ++i)
            {
                threads.emplace_back([&]() {
                    {
                        std::unique_lock<std::mutex> lock{
                            startMutex
                        };

                        ++readyCount;
                        startCondition.notify_all();

                        startCondition.wait(lock, [&]() {
                            return start;
                        });
                    }

                    for (
                        std::uint64_t j{0};
                        j < ordersPerThread;
                        ++j
                    )
                    {
                        const auto price{
                            100000 + (j % PRICE_LEVELS)
                        };

                        auto result{
                            book.addOrder(Side::Buy, price, 1)
                        };

                        benchmark::DoNotOptimize(result);
                    }
                });
            }

            {
                std::unique_lock<std::mutex> lock{
                    startMutex
                };

                startCondition.wait(lock, [&]() {
                    return readyCount == threadCount;
                });
            }

            state.ResumeTiming();

            {
                std::lock_guard<std::mutex> lock{
                    startMutex
                };

                start = true;
            }

            startCondition.notify_all();

            for (auto& thread : threads)
            {
                thread.join();
            }

            state.PauseTiming();
        }
    }

    state.SetItemsProcessed(
        state.iterations() *
        ordersPerThread *
        static_cast<std::uint64_t>(threadCount)
    );
}

BENCHMARK(BM_ConcurrentThroughput)
    ->Arg(1)
    ->Arg(2)
    ->Arg(4)
    ->Arg(8)
    ->UseRealTime()
    ->Unit(benchmark::kMillisecond);

// ---------------------------------------------------------
// 3. Average cancellation latency
//
// Measures:
//   Average time to cancel an existing order.
//
// Workload:
//   1,000,000 cancellations across 1,000 price levels.
//
// Excludes:
//   Initial order insertion.
//   OrderBook construction and destruction.
//
// Reports:
//   Average cancellation latency in microseconds.
// ---------------------------------------------------------

static void BM_CancellationLatency(benchmark::State& state)
{
    std::vector<double> latencies{};
    latencies.reserve(ORDER_COUNT);

    for (auto _ : state)
    {
        state.PauseTiming();

        {
            OrderBook book{};

            std::vector<std::uint64_t> orderIDs{};
            orderIDs.reserve(ORDER_COUNT);

            latencies.clear();

            for (std::uint64_t i{0}; i < ORDER_COUNT; ++i)
            {
                const auto price{
                    100000 + (i % PRICE_LEVELS)
                };

                auto result{
                    book.addOrder(Side::Buy, price, 1)
                };

                if (!result.orderID.has_value())
                {
                    throw std::runtime_error(
                        "Order insertion failed"
                    );
                }

                orderIDs.push_back(*result.orderID);
            }

            state.ResumeTiming();

            for (const auto orderID : orderIDs)
            {
                const auto start{Clock::now()};

                auto cancelled{
                    book.cancelOrder(orderID)
                };

                const auto end{Clock::now()};

                benchmark::DoNotOptimize(cancelled);

                latencies.push_back(
                    std::chrono::duration<double, std::micro>(
                        end - start
                    ).count()
                );
            }

            state.PauseTiming();
        }
    }

    const auto total{
        std::accumulate(
            latencies.begin(),
            latencies.end(),
            0.0
        )
    };

    state.counters["avg_us"] =
        total / static_cast<double>(latencies.size());

    state.SetItemsProcessed(
        state.iterations() * ORDER_COUNT
    );
}

BENCHMARK(BM_CancellationLatency)
    ->Iterations(1)
    ->UseRealTime()
    ->Unit(benchmark::kMillisecond);

// ---------------------------------------------------------
// 4. Insertion latency: P50 and P99
//
// Measures:
//   Individual order insertion latency.
//
// Workload:
//   1,000,000 nonmatching buy orders.
//   1,000 price levels.
//
// Excludes:
//   OrderBook construction and destruction.
//
// Reports:
//   P50 (median) latency in microseconds.
//   P99 latency in microseconds.
// ---------------------------------------------------------

static void BM_InsertionLatency(benchmark::State& state)
{
    std::vector<double> latencies{};
    latencies.reserve(ORDER_COUNT);

    for (auto _ : state)
    {
        state.PauseTiming();

        {
            OrderBook book{};

            latencies.clear();

            state.ResumeTiming();

            for (std::uint64_t i{0}; i < ORDER_COUNT; ++i)
            {
                const auto price{
                    100000 + (i % PRICE_LEVELS)
                };

                const auto start{Clock::now()};

                auto result{
                    book.addOrder(Side::Buy, price, 1)
                };

                const auto end{Clock::now()};

                benchmark::DoNotOptimize(result);

                latencies.push_back(
                    std::chrono::duration<double, std::micro>(
                        end - start
                    ).count()
                );
            }

            state.PauseTiming();
        }
    }

    std::sort(latencies.begin(), latencies.end());

    const auto percentile{[&](double p) {
        const auto index{
            static_cast<std::size_t>(
                p * static_cast<double>(latencies.size() - 1)
            )
        };

        return latencies[index];
    }};

    state.counters["p50_us"] = percentile(0.50);
    state.counters["p99_us"] = percentile(0.99);

    state.SetItemsProcessed(
        state.iterations() * ORDER_COUNT
    );
}

BENCHMARK(BM_InsertionLatency)
    ->Iterations(1)
    ->UseRealTime()
    ->Unit(benchmark::kMillisecond);

} // namespace

BENCHMARK_MAIN();
