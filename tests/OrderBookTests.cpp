#include "Exchange.h"
#include "OrderBook.h"
#include "Side.h"
#include "ExchangeError.h"

#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <thread>
#include <vector>

namespace {

using exchange::OrderBook;
using exchange::Exchange;
using exchange::Asset;
using exchange::TradingPair;
using exchange::AddOrderRequest;
using exchange::CancelOrderRequest;
using exchange::Side;
using exchange::ExchangeError;

constexpr TradingPair PAIR{Asset::XRP, Asset::USD};
constexpr TradingPair OTHER_PAIR{Asset::BTC, Asset::USD};
constexpr std::uint16_t MARKET_ID{1};

TEST(OrderSubmission, AddBuyOrder)
{
    OrderBook book{PAIR, MARKET_ID};
    auto result{book.addOrder(Side::Buy, 100, 50)};
    EXPECT_EQ(result.error, ExchangeError::None);
    ASSERT_TRUE(result.orderID.has_value());
    EXPECT_EQ(result.remainingQuantity, 50U);
    EXPECT_TRUE(result.trades.empty());
}

TEST(OrderSubmission, AddSellOrder)
{
    OrderBook book{PAIR, MARKET_ID};
    auto result{book.addOrder(Side::Sell, 100, 50)};
    EXPECT_EQ(result.error, ExchangeError::None);
    ASSERT_TRUE(result.orderID.has_value());
    EXPECT_EQ(result.remainingQuantity, 50U);
    EXPECT_TRUE(result.trades.empty());
}

TEST(OrderSubmission, RejectZeroPrice)
{
    OrderBook book{PAIR, MARKET_ID};
    auto result{book.addOrder(Side::Buy, 0, 50)};
    EXPECT_EQ(result.error, ExchangeError::InvalidPrice);
    EXPECT_FALSE(result.orderID.has_value());
    EXPECT_TRUE(result.trades.empty());
}

TEST(OrderSubmission, RejectZeroQuantity)
{
    OrderBook book{PAIR, MARKET_ID};
    auto result{book.addOrder(Side::Buy, 100, 0)};
    EXPECT_EQ(result.error, ExchangeError::InvalidQuantity);
    EXPECT_FALSE(result.orderID.has_value());
    EXPECT_TRUE(result.trades.empty());
}

TEST(OrderSubmission, RejectInvalidSide)
{
    OrderBook book{PAIR, MARKET_ID};
    auto result{book.addOrder(static_cast<Side>(99), 100, 50)};
    EXPECT_EQ(result.error, ExchangeError::InvalidSide);
    EXPECT_FALSE(result.orderID.has_value());
}

TEST(OrderSubmission, AssignUniqueSequentialIDs)
{
    OrderBook book{PAIR, MARKET_ID};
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
    OrderBook book{PAIR, MARKET_ID};
    auto bid{book.addOrder(Side::Buy, 99, 10)};
    auto ask{book.addOrder(Side::Sell, 100, 10)};

    EXPECT_TRUE(bid.trades.empty());
    EXPECT_TRUE(ask.trades.empty());
    EXPECT_EQ(ask.remainingQuantity, 10U);
}

TEST(Matching, ExactMatchAtSamePrice)
{
    OrderBook book{PAIR, MARKET_ID};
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
    OrderBook book{PAIR, MARKET_ID};
    auto bid{book.addOrder(Side::Buy, 110, 10)};
    auto ask{book.addOrder(Side::Sell, 90, 10)};

    ASSERT_EQ(ask.trades.size(), 1U);

    EXPECT_EQ(ask.trades[0].bidTrade.price, 110U);
    EXPECT_EQ(ask.trades[0].askTrade.price, 90U);
}

TEST(Matching, BidPartiallyFilled)
{
    OrderBook book{PAIR, MARKET_ID};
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
    OrderBook book{PAIR, MARKET_ID};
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
    OrderBook book{PAIR, MARKET_ID};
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
    OrderBook book{PAIR, MARKET_ID};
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
    OrderBook book{PAIR, MARKET_ID};

    (void)book.addOrder(Side::Sell, 100, 20);

    auto bid{book.addOrder(Side::Buy, 100, 50)};

    ASSERT_TRUE(bid.orderID.has_value());
    ASSERT_EQ(bid.trades.size(), 1U);

    EXPECT_EQ(bid.remainingQuantity, 30U);
    EXPECT_TRUE(book.cancelOrder(*bid.orderID));
}

TEST(Matching, BookCanMatchAgainAfterBothSidesRemoved)
{
    OrderBook book{PAIR, MARKET_ID};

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
    OrderBook book{PAIR, MARKET_ID};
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
    OrderBook book{PAIR, MARKET_ID};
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
    OrderBook book{PAIR, MARKET_ID};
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
    OrderBook book{PAIR, MARKET_ID};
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
    OrderBook book{PAIR, MARKET_ID};
    auto result{book.addOrder(Side::Buy, 100, 10)};

    ASSERT_TRUE(result.orderID.has_value());

    EXPECT_TRUE(book.cancelOrder(*result.orderID));
    EXPECT_FALSE(book.cancelOrder(*result.orderID));
}

TEST(Cancellation, CancelExistingSellOrder)
{
    OrderBook book{PAIR, MARKET_ID};
    auto result{book.addOrder(Side::Sell, 100, 10)};

    ASSERT_TRUE(result.orderID.has_value());

    EXPECT_TRUE(book.cancelOrder(*result.orderID));
    EXPECT_FALSE(book.cancelOrder(*result.orderID));
}

TEST(Cancellation, CancelUnknownOrder)
{
    OrderBook book{PAIR, MARKET_ID};

    EXPECT_FALSE(book.cancelOrder(999));
}

TEST(Cancellation, CancelFilledOrder)
{
    OrderBook book{PAIR, MARKET_ID};
    auto bid{book.addOrder(Side::Buy, 100, 10)};
    auto ask{book.addOrder(Side::Sell, 100, 10)};

    ASSERT_TRUE(bid.orderID.has_value());
    ASSERT_TRUE(ask.orderID.has_value());

    EXPECT_FALSE(book.cancelOrder(*bid.orderID));
    EXPECT_FALSE(book.cancelOrder(*ask.orderID));
}

TEST(Cancellation, CancelPartiallyFilledOrderPreventsFurtherMatching)
{
    OrderBook book{PAIR, MARKET_ID};
    auto bid{book.addOrder(Side::Buy, 100, 100)};

    (void)book.addOrder(Side::Sell, 100, 40);

    ASSERT_TRUE(bid.orderID.has_value());

    EXPECT_TRUE(book.cancelOrder(*bid.orderID));

    auto ask{book.addOrder(Side::Sell, 100, 60)};

    EXPECT_TRUE(ask.trades.empty());
}

TEST(Cancellation, CancelOneOrderPreservesOtherOrdersAtSamePrice)
{
    OrderBook book{PAIR, MARKET_ID};
    auto first{book.addOrder(Side::Buy, 100, 10)};
    auto second{book.addOrder(Side::Buy, 100, 10)};

    ASSERT_TRUE(first.orderID.has_value());
    ASSERT_TRUE(second.orderID.has_value());

    EXPECT_TRUE(book.cancelOrder(*first.orderID));

    auto ask{book.addOrder(Side::Sell, 100, 10)};

    ASSERT_EQ(ask.trades.size(), 1U);

    EXPECT_EQ(ask.trades[0].bidTrade.orderID, *second.orderID);
}

// ---------------------------------------------------------
// Phase 2: Market registration
// ---------------------------------------------------------

TEST(MarketRegistration, RegisterDistinctMarkets)
{
    Exchange engine;

    EXPECT_EQ(
        engine.registerMarket(PAIR),
        ExchangeError::None
    );

    EXPECT_EQ(
        engine.registerMarket(OTHER_PAIR),
        ExchangeError::None
    );
}

TEST(MarketRegistration, RejectIdenticalAssets)
{
    Exchange engine;

    EXPECT_EQ(
        engine.registerMarket({Asset::XRP, Asset::XRP}),
        ExchangeError::InvalidTradingPair
    );
}

TEST(MarketRegistration, RejectDuplicateAndReverseMarket)
{
    Exchange engine;

    ASSERT_EQ(
        engine.registerMarket(PAIR),
        ExchangeError::None
    );

    EXPECT_EQ(
        engine.registerMarket(PAIR),
        ExchangeError::MarketAlreadyExists
    );

    EXPECT_EQ(
        engine.registerMarket({Asset::USD, Asset::XRP}),
        ExchangeError::MarketAlreadyExists
    );
}

// ---------------------------------------------------------
// Phase 2: Market-specific order IDs
// ---------------------------------------------------------

TEST(OrderSubmission, IDsEncodeMarketAndAreDistinctAcrossBooks)
{
    OrderBook first{PAIR, 1};
    OrderBook second{OTHER_PAIR, 2};

    auto a{first.addOrder(Side::Buy, 100, 1)};
    auto b{second.addOrder(Side::Buy, 100, 1)};

    ASSERT_TRUE(a.orderID.has_value());
    ASSERT_TRUE(b.orderID.has_value());

    EXPECT_NE(*a.orderID, *b.orderID);

    EXPECT_EQ(*a.orderID >> 48, 1U);
    EXPECT_EQ(*b.orderID >> 48, 2U);

    EXPECT_FALSE(first.cancelOrder(*b.orderID));
    EXPECT_FALSE(second.cancelOrder(*a.orderID));
}

// ---------------------------------------------------------
// Phase 2: Request routing
// ---------------------------------------------------------

TEST(RequestRouting, RejectUnknownMarket)
{
    Exchange engine;

    ASSERT_EQ(
        engine.registerMarket(PAIR),
        ExchangeError::None
    );

    engine.start();

    EXPECT_EQ(
        engine.submitRequest(AddOrderRequest{
            OTHER_PAIR,
            Side::Buy,
            100,
            1
        }),
        ExchangeError::MarketNotFound
    );

    EXPECT_EQ(
        engine.submitRequest(CancelOrderRequest{
            (std::uint64_t{2} << 48) | 1
        }),
        ExchangeError::MarketNotFound
    );

    engine.stop();
}

TEST(RequestRouting, AcceptRequestsForRegisteredMarkets)
{
    Exchange engine;

    ASSERT_EQ(
        engine.registerMarket(PAIR),
        ExchangeError::None
    );

    ASSERT_EQ(
        engine.registerMarket(OTHER_PAIR),
        ExchangeError::None
    );

    engine.start();

    EXPECT_EQ(
        engine.submitRequest(AddOrderRequest{
            PAIR,
            Side::Buy,
            100,
            1
        }),
        ExchangeError::None
    );

    EXPECT_EQ(
        engine.submitRequest(AddOrderRequest{
            OTHER_PAIR,
            Side::Sell,
            100,
            1
        }),
        ExchangeError::None
    );

    EXPECT_EQ(
        engine.submitRequest(CancelOrderRequest{
            (std::uint64_t{1} << 48) | 1
        }),
        ExchangeError::None
    );

    engine.stop();
}

// ---------------------------------------------------------
// Phase 2: Concurrent request submissions
// ---------------------------------------------------------

TEST(Concurrency, ConcurrentRequestsAreAccepted)
{
    Exchange engine;

    ASSERT_EQ(
        engine.registerMarket(PAIR),
        ExchangeError::None
    );

    ASSERT_EQ(
        engine.registerMarket(OTHER_PAIR),
        ExchangeError::None
    );

    engine.start();

    constexpr int threadCount{4};
    constexpr int ordersPerThread{100};

    std::atomic<int> accepted{0};
    std::vector<std::thread> threads;

    for (int t{0}; t < threadCount; ++t)
    {
        threads.emplace_back([&, t]()
        {
            const auto pair{
                t % 2 == 0 ? PAIR : OTHER_PAIR
            };

            for (int i{0}; i < ordersPerThread; ++i)
            {
                auto result{
                    engine.submitRequest(AddOrderRequest{
                        pair,
                        Side::Buy,
                        100,
                        1
                    })
                };

                if (result == ExchangeError::None)
                    ++accepted;
            }
        });
    }

    for (auto& thread : threads)
        thread.join();

    engine.stop();

    EXPECT_EQ(
        accepted.load(),
        threadCount * ordersPerThread
    );
}

} // namespace
