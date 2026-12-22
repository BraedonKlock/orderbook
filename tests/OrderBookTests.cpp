#include "OrderBook.h"
#include "Side.h"
#include "ExchangeError.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <thread>
#include <unordered_set>
#include <vector>

namespace {
using exchange::OrderBook;
using exchange::Side;
using exchange::ExchangeError;

TEST(OrderSubmission, AddBuyOrder)
{
    OrderBook book{};
    auto result{book.addOrder(Side::Buy, 100, 50)};
    EXPECT_EQ(result.error, ExchangeError::None);
    ASSERT_TRUE(result.orderID.has_value());
    EXPECT_EQ(result.remainingQuantity, 50U);
    EXPECT_TRUE(result.trades.empty());
}

TEST(OrderSubmission, AddSellOrder)
{
    OrderBook book{};
    auto result{book.addOrder(Side::Sell, 100, 50)};
    EXPECT_EQ(result.error, ExchangeError::None);
    ASSERT_TRUE(result.orderID.has_value());
    EXPECT_EQ(result.remainingQuantity, 50U);
    EXPECT_TRUE(result.trades.empty());
}

TEST(OrderSubmission, RejectZeroPrice)
{
    OrderBook book{};
    auto result{book.addOrder(Side::Buy, 0, 50)};
    EXPECT_EQ(result.error, ExchangeError::InvalidPrice);
    EXPECT_FALSE(result.orderID.has_value());
    EXPECT_TRUE(result.trades.empty());
}

TEST(OrderSubmission, RejectZeroQuantity)
{
    OrderBook book{};
    auto result{book.addOrder(Side::Buy, 100, 0)};
    EXPECT_EQ(result.error, ExchangeError::InvalidQuantity);
    EXPECT_FALSE(result.orderID.has_value());
    EXPECT_TRUE(result.trades.empty());
}

TEST(OrderSubmission, RejectInvalidSide)
{
    OrderBook book{};
    auto result{book.addOrder(static_cast<Side>(99), 100, 50)};
    EXPECT_EQ(result.error, ExchangeError::InvalidSide);
    EXPECT_FALSE(result.orderID.has_value());
}

TEST(OrderSubmission, AssignUniqueSequentialIDs)
{
    OrderBook book{};
    auto first{book.addOrder(Side::Buy, 100, 10)};
    auto second{book.addOrder(Side::Buy, 100, 10)};
    auto third{book.addOrder(Side::Sell, 200, 10)};
    ASSERT_TRUE(first.orderID.has_value());
    ASSERT_TRUE(second.orderID.has_value());
    ASSERT_TRUE(third.orderID.has_value());
    EXPECT_EQ(*second.orderID, *first.orderID + 1);
    EXPECT_EQ(*third.orderID, *second.orderID + 1);
}

TEST(Matching, NonCrossingOrdersDoNotTrade)
{
    OrderBook book{};
    auto bid{book.addOrder(Side::Buy, 99, 10)};
    auto ask{book.addOrder(Side::Sell, 100, 10)};
    EXPECT_TRUE(bid.trades.empty());
    EXPECT_TRUE(ask.trades.empty());
    EXPECT_EQ(ask.remainingQuantity, 10U);
}

TEST(Matching, ExactMatchAtSamePrice)
{
    OrderBook book{};
    auto bid{book.addOrder(Side::Buy, 100, 10)};
    auto ask{book.addOrder(Side::Sell, 100, 10)};
    ASSERT_TRUE(bid.orderID.has_value());
    ASSERT_TRUE(ask.orderID.has_value());
    ASSERT_EQ(ask.trades.size(), 1U);
    EXPECT_EQ(ask.trades[0].bidTrade.orderID, *bid.orderID);
    EXPECT_EQ(ask.trades[0].askTrade.orderID, *ask.orderID);
    EXPECT_EQ(ask.trades[0].bidTrade.quantity, 10U);
    EXPECT_EQ(ask.trades[0].askTrade.quantity, 10U);
    EXPECT_EQ(ask.remainingQuantity, 0U);
    EXPECT_FALSE(book.cancelOrder(*bid.orderID));
    EXPECT_FALSE(book.cancelOrder(*ask.orderID));
}

TEST(Matching, CrossingPricesTrade)
{
    OrderBook book{};
    auto bid{book.addOrder(Side::Buy, 110, 10)};
    auto ask{book.addOrder(Side::Sell, 90, 10)};
    ASSERT_EQ(ask.trades.size(), 1U);
    EXPECT_EQ(ask.trades[0].bidTrade.price, 110U);
    EXPECT_EQ(ask.trades[0].askTrade.price, 90U);
}

TEST(Matching, BidPartiallyFilled)
{
    OrderBook book{};
    auto bid{book.addOrder(Side::Buy, 100, 100)};
    auto ask{book.addOrder(Side::Sell, 100, 60)};
    ASSERT_TRUE(bid.orderID.has_value());
    ASSERT_EQ(ask.trades.size(), 1U);
    EXPECT_EQ(ask.trades[0].bidTrade.quantity, 60U);
    EXPECT_EQ(ask.remainingQuantity, 0U);
    auto nextAsk{book.addOrder(Side::Sell, 100, 40)};
    ASSERT_EQ(nextAsk.trades.size(), 1U);
    EXPECT_EQ(nextAsk.trades[0].bidTrade.orderID, *bid.orderID);
    EXPECT_EQ(nextAsk.trades[0].bidTrade.quantity, 40U);
    EXPECT_FALSE(book.cancelOrder(*bid.orderID));
}

TEST(Matching, AskPartiallyFilled)
{
    OrderBook book{};
    auto ask{book.addOrder(Side::Sell, 100, 100)};
    auto bid{book.addOrder(Side::Buy, 100, 60)};
    ASSERT_TRUE(ask.orderID.has_value());
    ASSERT_EQ(bid.trades.size(), 1U);
    EXPECT_EQ(bid.remainingQuantity, 0U);
    auto nextBid{book.addOrder(Side::Buy, 100, 40)};
    ASSERT_EQ(nextBid.trades.size(), 1U);
    EXPECT_EQ(nextBid.trades[0].askTrade.orderID, *ask.orderID);
    EXPECT_EQ(nextBid.trades[0].askTrade.quantity, 40U);
    EXPECT_FALSE(book.cancelOrder(*ask.orderID));
}

TEST(Matching, IncomingBidMatchesMultipleAsks)
{
    OrderBook book{};
    auto ask1{book.addOrder(Side::Sell, 90, 10)};
    auto ask2{book.addOrder(Side::Sell, 95, 20)};
    auto bid{book.addOrder(Side::Buy, 100, 30)};
    ASSERT_TRUE(ask1.orderID.has_value());
    ASSERT_TRUE(ask2.orderID.has_value());
    ASSERT_EQ(bid.trades.size(), 2U);
    EXPECT_EQ(bid.trades[0].askTrade.orderID, *ask1.orderID);
    EXPECT_EQ(bid.trades[1].askTrade.orderID, *ask2.orderID);
    EXPECT_EQ(bid.remainingQuantity, 0U);
}

TEST(Matching, IncomingAskMatchesMultipleBids)
{
    OrderBook book{};
    auto bid1{book.addOrder(Side::Buy, 110, 10)};
    auto bid2{book.addOrder(Side::Buy, 105, 20)};
    auto ask{book.addOrder(Side::Sell, 100, 30)};
    ASSERT_TRUE(bid1.orderID.has_value());
    ASSERT_TRUE(bid2.orderID.has_value());
    ASSERT_EQ(ask.trades.size(), 2U);
    EXPECT_EQ(ask.trades[0].bidTrade.orderID, *bid1.orderID);
    EXPECT_EQ(ask.trades[1].bidTrade.orderID, *bid2.orderID);
    EXPECT_EQ(ask.remainingQuantity, 0U);
}

TEST(Matching, IncomingOrderRetainsUnfilledQuantity)
{
    OrderBook book{};
    (void)book.addOrder(Side::Sell, 100, 20);
    auto bid{book.addOrder(Side::Buy, 100, 50)};
    ASSERT_TRUE(bid.orderID.has_value());
    ASSERT_EQ(bid.trades.size(), 1U);
    EXPECT_EQ(bid.remainingQuantity, 30U);
    EXPECT_TRUE(book.cancelOrder(*bid.orderID));
}

TEST(Matching, BookCanMatchAgainAfterBothSidesRemoved)
{
    OrderBook book{};
    (void)book.addOrder(Side::Buy, 100, 10);
    auto first{book.addOrder(Side::Sell, 100, 10)};
    ASSERT_EQ(first.trades.size(), 1U);
    (void)book.addOrder(Side::Sell, 90, 5);
    auto second{book.addOrder(Side::Buy, 90, 5)};
    ASSERT_EQ(second.trades.size(), 1U);
    EXPECT_EQ(second.trades[0].bidTrade.quantity, 5U);
}

TEST(PriceTimePriority, HighestBidMatchesFirst)
{
    OrderBook book{};
    auto low{book.addOrder(Side::Buy, 100, 10)};
    auto high{book.addOrder(Side::Buy, 110, 10)};
    auto ask{book.addOrder(Side::Sell, 90, 10)};
    ASSERT_TRUE(high.orderID.has_value());
    ASSERT_TRUE(low.orderID.has_value());
    ASSERT_EQ(ask.trades.size(), 1U);
    EXPECT_EQ(ask.trades[0].bidTrade.orderID, *high.orderID);
    EXPECT_TRUE(book.cancelOrder(*low.orderID));
}

TEST(PriceTimePriority, LowestAskMatchesFirst)
{
    OrderBook book{};
    auto high{book.addOrder(Side::Sell, 100, 10)};
    auto low{book.addOrder(Side::Sell, 90, 10)};
    auto bid{book.addOrder(Side::Buy, 110, 10)};
    ASSERT_TRUE(low.orderID.has_value());
    ASSERT_TRUE(high.orderID.has_value());
    ASSERT_EQ(bid.trades.size(), 1U);
    EXPECT_EQ(bid.trades[0].askTrade.orderID, *low.orderID);
    EXPECT_TRUE(book.cancelOrder(*high.orderID));
}

TEST(PriceTimePriority, BuyOrdersAtSamePriceAreFIFO)
{
    OrderBook book{};
    auto first{book.addOrder(Side::Buy, 100, 10)};
    auto second{book.addOrder(Side::Buy, 100, 10)};
    auto ask{book.addOrder(Side::Sell, 100, 15)};
    ASSERT_TRUE(first.orderID.has_value());
    ASSERT_TRUE(second.orderID.has_value());
    ASSERT_EQ(ask.trades.size(), 2U);
    EXPECT_EQ(ask.trades[0].bidTrade.orderID, *first.orderID);
    EXPECT_EQ(ask.trades[0].bidTrade.quantity, 10U);
    EXPECT_EQ(ask.trades[1].bidTrade.orderID, *second.orderID);
    EXPECT_EQ(ask.trades[1].bidTrade.quantity, 5U);
}

TEST(PriceTimePriority, SellOrdersAtSamePriceAreFIFO)
{
    OrderBook book{};
    auto first{book.addOrder(Side::Sell, 100, 10)};
    auto second{book.addOrder(Side::Sell, 100, 10)};
    auto bid{book.addOrder(Side::Buy, 100, 15)};
    ASSERT_TRUE(first.orderID.has_value());
    ASSERT_TRUE(second.orderID.has_value());
    ASSERT_EQ(bid.trades.size(), 2U);
    EXPECT_EQ(bid.trades[0].askTrade.orderID, *first.orderID);
    EXPECT_EQ(bid.trades[0].askTrade.quantity, 10U);
    EXPECT_EQ(bid.trades[1].askTrade.orderID, *second.orderID);
    EXPECT_EQ(bid.trades[1].askTrade.quantity, 5U);
}

TEST(Cancellation, CancelExistingBuyOrder)
{
    OrderBook book{};
    auto result{book.addOrder(Side::Buy, 100, 10)};
    ASSERT_TRUE(result.orderID.has_value());
    EXPECT_TRUE(book.cancelOrder(*result.orderID));
    EXPECT_FALSE(book.cancelOrder(*result.orderID));
}

TEST(Cancellation, CancelExistingSellOrder)
{
    OrderBook book{};
    auto result{book.addOrder(Side::Sell, 100, 10)};
    ASSERT_TRUE(result.orderID.has_value());
    EXPECT_TRUE(book.cancelOrder(*result.orderID));
    EXPECT_FALSE(book.cancelOrder(*result.orderID));
}

TEST(Cancellation, CancelUnknownOrder)
{
    OrderBook book{};
    EXPECT_FALSE(book.cancelOrder(999));
}

TEST(Cancellation, CancelFilledOrder)
{
    OrderBook book{};
    auto bid{book.addOrder(Side::Buy, 100, 10)};
    auto ask{book.addOrder(Side::Sell, 100, 10)};
    ASSERT_TRUE(bid.orderID.has_value());
    ASSERT_TRUE(ask.orderID.has_value());
    EXPECT_FALSE(book.cancelOrder(*bid.orderID));
    EXPECT_FALSE(book.cancelOrder(*ask.orderID));
}

TEST(Cancellation, CancelPartiallyFilledOrderPreventsFurtherMatching)
{
    OrderBook book{};
    auto bid{book.addOrder(Side::Buy, 100, 100)};
    (void)book.addOrder(Side::Sell, 100, 40);
    ASSERT_TRUE(bid.orderID.has_value());
    EXPECT_TRUE(book.cancelOrder(*bid.orderID));
    auto ask{book.addOrder(Side::Sell, 100, 60)};
    EXPECT_TRUE(ask.trades.empty());
}

TEST(Cancellation, CancelOneOrderPreservesOtherOrdersAtSamePrice)
{
    OrderBook book{};
    auto first{book.addOrder(Side::Buy, 100, 10)};
    auto second{book.addOrder(Side::Buy, 100, 10)};
    ASSERT_TRUE(first.orderID.has_value());
    ASSERT_TRUE(second.orderID.has_value());
    EXPECT_TRUE(book.cancelOrder(*first.orderID));
    auto ask{book.addOrder(Side::Sell, 100, 10)};
    ASSERT_EQ(ask.trades.size(), 1U);
    EXPECT_EQ(ask.trades[0].bidTrade.orderID, *second.orderID);
}

TEST(Concurrency, ConcurrentBuySubmissionsHaveUniqueIDs)
{
    OrderBook book{};
    constexpr int threadCount{4};
    constexpr int ordersPerThread{100};
    std::vector<std::thread> threads{};
    std::vector<std::uint64_t> ids{};
    std::mutex idsMutex{};
    std::atomic<int> failures{0};

    for (int t{0}; t < threadCount; ++t)
    {
        threads.emplace_back([&]() {
            for (int i{0}; i < ordersPerThread; ++i)
            {
                auto result{book.addOrder(Side::Buy, 100, 1)};
                if (result.error != ExchangeError::None || !result.orderID.has_value())
                {
                    ++failures;
                    continue;
                }
                std::lock_guard<std::mutex> lock{idsMutex};
                ids.push_back(*result.orderID);
            }
        });
    }
    for (auto& thread : threads)
        thread.join();

    EXPECT_EQ(failures.load(), 0);
    EXPECT_EQ(ids.size(), static_cast<std::size_t>(threadCount * ordersPerThread));
    std::unordered_set<std::uint64_t> uniqueIDs{ids.begin(), ids.end()};
    EXPECT_EQ(uniqueIDs.size(), ids.size());
}

TEST(Concurrency, ConcurrentSellSubmissionsHaveUniqueIDs)
{
    OrderBook book{};
    constexpr int threadCount{4};
    constexpr int ordersPerThread{100};
    std::vector<std::thread> threads{};
    std::vector<std::uint64_t> ids{};
    std::mutex idsMutex{};
    std::atomic<int> failures{0};

    for (int t{0}; t < threadCount; ++t)
    {
        threads.emplace_back([&]() {
            for (int i{0}; i < ordersPerThread; ++i)
            {
                auto result{book.addOrder(Side::Sell, 100, 1)};
                if (result.error != ExchangeError::None || !result.orderID.has_value())
                {
                    ++failures;
                    continue;
                }
                std::lock_guard<std::mutex> lock{idsMutex};
                ids.push_back(*result.orderID);
            }
        });
    }
    for (auto& thread : threads)
        thread.join();

    EXPECT_EQ(failures.load(), 0);
    EXPECT_EQ(ids.size(), static_cast<std::size_t>(threadCount * ordersPerThread));
    std::unordered_set<std::uint64_t> uniqueIDs{ids.begin(), ids.end()};
    EXPECT_EQ(uniqueIDs.size(), ids.size());
}

TEST(Concurrency, ConcurrentCancellationSucceedsExactlyOnce)
{
    OrderBook book{};
    auto result{book.addOrder(Side::Buy, 100, 10)};
    ASSERT_TRUE(result.orderID.has_value());
    const auto orderID{*result.orderID};
    std::atomic<int> successes{0};
    std::vector<std::thread> threads{};
    for (int i{0}; i < 8; ++i)
    {
        threads.emplace_back([&]() {
            if (book.cancelOrder(orderID))
                ++successes;
        });
    }
    for (auto& thread : threads)
        thread.join();
    EXPECT_EQ(successes.load(), 1);
}

TEST(Concurrency, ConcurrentCrossingSubmissionsPreserveTotalTradedQuantity)
{
    OrderBook book{};
    constexpr int count{100};
    std::atomic<int> failures{0};
    std::atomic<int> tradedQuantity{0};

    auto submit{[&](Side side) {
        for (int i{0}; i < count; ++i)
        {
            auto result{book.addOrder(side, 100, 1)};
            if (result.error != ExchangeError::None)
            {
                ++failures;
                continue;
            }
            for (const auto& trade : result.trades)
                tradedQuantity += static_cast<int>(trade.bidTrade.quantity);
        }
    }};

    std::thread buyers{submit, Side::Buy};
    std::thread sellers{submit, Side::Sell};
    buyers.join();
    sellers.join();

    EXPECT_EQ(failures.load(), 0);
    EXPECT_EQ(tradedQuantity.load(), count);
}
} // namespace
