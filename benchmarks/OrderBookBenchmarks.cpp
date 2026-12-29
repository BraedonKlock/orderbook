#include "Exchange.h"
#include "OrderBook.h"
#include "Side.h"

#include <benchmark/benchmark.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <latch>
#include <thread>
#include <vector>

namespace {

using exchange::Asset;
using exchange::Exchange;
using exchange::ExchangeError;
using exchange::AddOrderRequest;
using exchange::CancelOrderRequest;
using exchange::OrderBook;
using exchange::Side;
using exchange::TradingPair;

using Clock = std::chrono::steady_clock;

constexpr std::uint64_t ORDER_COUNT{1'000'000};
constexpr std::uint64_t PRICE_LEVELS{1'000};
constexpr std::uint64_t PRICE{100'000'000};

constexpr TradingPair PAIR{Asset::XRP, Asset::USD};
constexpr std::uint16_t MARKET_ID{1};

constexpr std::array<TradingPair, 8> MARKETS{{
    {Asset::XRP, Asset::USD},
    {Asset::BTC, Asset::USD},
    {Asset::ETH, Asset::USD},
    {Asset::XRP, Asset::CAD},
    {Asset::BTC, Asset::CAD},
    {Asset::ETH, Asset::CAD},
    {Asset::XRP, Asset::BTC},
    {Asset::XRP, Asset::ETH}
}};

// ---------------------------------------------------------
// 1. Mixed order book throughput
//
// Workload:
//   50% resting order insertions.
//   25% crossing order submissions.
//   25% cancellations.
//
// Reports:
//   Successfully completed requests per second.
//   Executed trades per second.
// ---------------------------------------------------------

static void BM_MixedThroughput(benchmark::State& state)
{
    std::uint64_t totalTrades{0};

    for (auto _ : state)
    {
        state.PauseTiming();

        {
            OrderBook book{PAIR, MARKET_ID};

            state.ResumeTiming();

            for (std::uint64_t i{0}; i < ORDER_COUNT / 4; ++i)
            {
                const auto price{
                    PRICE + (i % PRICE_LEVELS)
                };

                auto first{
                    book.addOrder(Side::Buy, price, 1)
                };

                auto second{
                    book.addOrder(Side::Buy, price, 1)
                };

                auto matched{
                    book.addOrder(Side::Sell, price, 1)
                };

                if (
                    first.error != ExchangeError::None ||
                    second.error != ExchangeError::None ||
                    matched.error != ExchangeError::None ||
                    !second.orderID.has_value() ||
                    matched.trades.size() != 1 ||
                    matched.remainingQuantity != 0
                )
                {
                    state.SkipWithError("Order execution failed");
                    return;
                }

                if (!book.cancelOrder(*second.orderID))
                {
                    state.SkipWithError("Cancellation failed");
                    return;
                }

                totalTrades += matched.trades.size();
            }

            state.PauseTiming();
        }

        state.ResumeTiming();
    }

    state.SetItemsProcessed(
        state.iterations() * ORDER_COUNT
    );

    state.counters["trades_per_second"] =
        benchmark::Counter(
            static_cast<double>(totalTrades),
            benchmark::Counter::kIsRate
        );
}

BENCHMARK(BM_MixedThroughput)
    ->UseRealTime()
    ->Unit(benchmark::kMillisecond);

// ---------------------------------------------------------
// 2. Matching throughput
//
// Workload:
//   1,000,000 resting buy orders.
//   1,000,000 crossing sell orders.
//
// Excludes:
//   Initial liquidity creation.
//
// Reports:
//   Successfully executed trades per second.
// ---------------------------------------------------------

static void BM_MatchingThroughput(benchmark::State& state)
{
    std::uint64_t totalTrades{0};

    for (auto _ : state)
    {
        state.PauseTiming();

        {
            OrderBook book{PAIR, MARKET_ID};

            for (std::uint64_t i{0}; i < ORDER_COUNT; ++i)
            {
                auto result{
                    book.addOrder(Side::Buy, PRICE, 1)
                };

                if (result.error != ExchangeError::None)
                {
                    state.SkipWithError("Liquidity creation failed");
                    return;
                }
            }

            state.ResumeTiming();

            for (std::uint64_t i{0}; i < ORDER_COUNT; ++i)
            {
                auto result{
                    book.addOrder(Side::Sell, PRICE, 1)
                };

                if (
                    result.error != ExchangeError::None ||
                    result.trades.size() != 1 ||
                    result.remainingQuantity != 0
                )
                {
                    state.SkipWithError("Matching failed");
                    return;
                }

                totalTrades += result.trades.size();

                benchmark::DoNotOptimize(result);
            }

            state.PauseTiming();
        }

        state.ResumeTiming();
    }

    state.SetItemsProcessed(totalTrades);

    state.counters["trades_per_second"] =
        benchmark::Counter(
            static_cast<double>(totalTrades),
            benchmark::Counter::kIsRate
        );
}

BENCHMARK(BM_MatchingThroughput)
    ->UseRealTime()
    ->Unit(benchmark::kMillisecond);

// ---------------------------------------------------------
// 3. Matching latency
//
// Measures:
//   Time required to execute an individual crossing order.
//
// Reports:
//   P50, P95, P99 and P99.9 latency in nanoseconds.
// ---------------------------------------------------------

static void BM_MatchingLatency(benchmark::State& state)
{
    std::vector<double> latencies;
    latencies.reserve(ORDER_COUNT);

    for (auto _ : state)
    {
        state.PauseTiming();

        {
            OrderBook book{PAIR, MARKET_ID};

            latencies.clear();

            for (std::uint64_t i{0}; i < ORDER_COUNT; ++i)
            {
                auto result{
                    book.addOrder(Side::Buy, PRICE, 1)
                };

                if (result.error != ExchangeError::None)
                {
                    state.SkipWithError("Liquidity creation failed");
                    return;
                }
            }

            state.ResumeTiming();

            for (std::uint64_t i{0}; i < ORDER_COUNT; ++i)
            {
                const auto start{Clock::now()};

                auto result{
                    book.addOrder(Side::Sell, PRICE, 1)
                };

                const auto end{Clock::now()};

                if (
                    result.error != ExchangeError::None ||
                    result.trades.size() != 1 ||
                    result.remainingQuantity != 0
                )
                {
                    state.SkipWithError("Matching failed");
                    return;
                }

                latencies.push_back(
                    std::chrono::duration<double, std::nano>(
                        end - start
                    ).count()
                );
            }

            state.PauseTiming();
        }

        state.ResumeTiming();
    }

    std::sort(latencies.begin(), latencies.end());

    const auto percentile{[&](double p)
    {
        const auto index{
            static_cast<std::size_t>(
                p * static_cast<double>(latencies.size() - 1)
            )
        };

        return latencies[index];
    }};

    state.counters["p50_ns"] = percentile(0.50);
    state.counters["p95_ns"] = percentile(0.95);
    state.counters["p99_ns"] = percentile(0.99);
    state.counters["p999_ns"] = percentile(0.999);

    state.SetItemsProcessed(
        state.iterations() * ORDER_COUNT
    );
}

BENCHMARK(BM_MatchingLatency)
    ->Iterations(1)
    ->UseRealTime()
    ->Unit(benchmark::kMillisecond);

// ---------------------------------------------------------
// 4. Parallel market scalability
//
// Workload:
//   1,000,000 total order submissions.
//   Alternating crossing buy and sell orders.
//   One producer per market.
//   One matching worker per market.
//
// Tests:
//   1, 2, 4 and 8 independent markets.
//
// Includes:
//   Request routing.
//   Queue synchronization.
//   Matching execution.
//   Queue draining and worker shutdown.
//
// Reports:
//   Aggregate request throughput.
// ---------------------------------------------------------

static void BM_MultiMarketThroughput(benchmark::State& state)
{
    const auto marketCount{
        static_cast<int>(state.range(0))
    };

    const auto ordersPerMarket{
        ORDER_COUNT /
        static_cast<std::uint64_t>(marketCount)
    };

    for (auto _ : state)
    {
        state.PauseTiming();

        {
            Exchange engine;

            for (int i{0}; i < marketCount; ++i)
            {
                if (
                    engine.registerMarket(MARKETS[i]) !=
                    ExchangeError::None
                )
                {
                    state.SkipWithError("Market registration failed");
                    return;
                }
            }

            engine.start();

            std::vector<std::thread> producers;
            producers.reserve(marketCount);

            std::latch ready{marketCount};
            std::latch start{1};

            std::atomic<bool> failed{false};

            for (int i{0}; i < marketCount; ++i)
            {
                producers.emplace_back([&, i]()
                {
                    ready.count_down();
                    start.wait();

                    for (
                        std::uint64_t j{0};
                        j < ordersPerMarket;
                        ++j
                    )
                    {
                        const auto side{
                            j % 2 == 0
                                ? Side::Buy
                                : Side::Sell
                        };

                        auto result{
                            engine.submitRequest(AddOrderRequest{
                                MARKETS[i],
                                side,
                                PRICE,
                                1
                            })
                        };

                        if (result != ExchangeError::None)
                        {
                            failed.store(
                                true,
                                std::memory_order_relaxed
                            );

                            break;
                        }
                    }
                });
            }

            ready.wait();

            state.ResumeTiming();

            start.count_down();

            for (auto& producer : producers)
            {
                producer.join();
            }

            engine.stop();

            state.PauseTiming();

            if (failed.load(std::memory_order_relaxed))
            {
                state.SkipWithError("Request submission failed");
                return;
            }
        }

        state.ResumeTiming();
    }

    state.SetItemsProcessed(
        state.iterations() *
        ordersPerMarket *
        static_cast<std::uint64_t>(marketCount)
    );
}

BENCHMARK(BM_MultiMarketThroughput)
    ->Arg(1)
    ->Arg(2)
    ->Arg(4)
    ->Arg(8)
    ->UseRealTime()
    ->Unit(benchmark::kMillisecond);

} // namespace

BENCHMARK_MAIN();
