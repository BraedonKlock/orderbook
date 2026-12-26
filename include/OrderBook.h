#pragma once

#include "AddOrderResult.h"
#include "Order.h"
#include "OrderLocation.h"
#include "Side.h"
#include "Trade.h"
#include "TradingPair.h"

#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace exchange {

class OrderBook
{
private:
    const TradingPair pair_;
    const std::uint16_t marketID_;

    std::map<std::uint64_t, std::list<Order>, std::greater<std::uint64_t>> bids_;
    std::map<std::uint64_t, std::list<Order>, std::less<std::uint64_t>> asks_;
    std::unordered_map<std::uint64_t, OrderLocation> orders_;
    std::uint64_t nextOrderID_{1};
    std::mutex mutex_;

public:
    OrderBook(TradingPair pair) : pair_{pair}i, marketID_{marketID}{};
    
    OrderBook(const OrderBook&) = delete;
    OrderBook& operator=(const OrderBook&) = delete;

    OrderBook(OrderBook&&) = delete;
    OrderBook& operator=(OrderBook&&) = delete;
    
    [[nodiscard]] AddOrderResult addOrder(Side side, std::uint64_t price, std::uint64_t quantity);
    [[nodiscard]] bool cancelOrder(std::uint64_t orderID);

private:
    [[nodiscard]] std::vector<Trade> matchOrders();
};

} // namespace exchange
