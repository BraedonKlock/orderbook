#include "ExchangeError.h"
#include "OrderBook.h"

#include <iterator>
#include <optional>
#include <utility>

exchange::AddOrderResult exchange::OrderBook::addOrder(Side side, std::uint64_t price, std::uint64_t quantity)
{

    if (side != Side::Buy && side != Side::Sell)
        return {std::nullopt, 0, {}, ExchangeError::InvalidSide};

    if (price == 0)
        return {std::nullopt, 0, {}, ExchangeError::InvalidPrice};

    if (quantity == 0)
        return {std::nullopt, 0, {}, ExchangeError::InvalidQuantity};

    std::lock_guard<std::mutex> lock{mutex_};
        
    auto orderID{nextOrderID_};
    
    if (side == Side::Buy)
        bids_[price].emplace_back(orderID, side, price, quantity);
    else
        asks_[price].emplace_back(orderID, side, price, quantity);
    
    auto locationIterator{
        side == Side::Buy
        ? std::prev(bids_[price].end())
        : std::prev(asks_[price].end())
    };

    orders_.emplace(orderID, OrderLocation{price, locationIterator, side});

    ++nextOrderID_;

    auto trades{matchOrders()};
    
    std::uint64_t remainingQuantity{0};

    auto orderIterator{orders_.find(orderID)};

    if (orderIterator != orders_.end())
        remainingQuantity = orderIterator->second.iterator->getRemainingQuantity();
    
    return {orderID, remainingQuantity, std::move(trades), exchange::ExchangeError::None};
}

bool exchange::OrderBook::cancelOrder(std::uint64_t orderID)
{
    std::lock_guard<std::mutex> lock{mutex_};

    auto orderIndexIterator{orders_.find(orderID)};

    if (orderIndexIterator == orders_.end())
        return false;

    const auto& orderLocation{orderIndexIterator->second};

    if (orderLocation.side == Side::Buy)
    {
        auto bidPriceLevelIterator{bids_.find(orderLocation.price)};

        bidPriceLevelIterator->second.erase(orderLocation.iterator);

        if (bidPriceLevelIterator->second.empty())
            bids_.erase(bidPriceLevelIterator);
    }
    else
    {
        auto askPriceLevelIterator{asks_.find(orderLocation.price)};

        askPriceLevelIterator->second.erase(orderLocation.iterator);

        if (askPriceLevelIterator->second.empty())
            asks_.erase(askPriceLevelIterator);
    }

    orders_.erase(orderIndexIterator);

    return true;
}

std::vector<exchange::Trade> exchange::OrderBook::matchOrders()
{
    return {};
}
