#include "Order.h"

#include <cstdint>
#include <stdexcept>

std::uint64_t exchange::Order::getOrderID() const
{
    return orderID_;
}

exchange::Side exchange::Order::getSide() const
{
    return side_;
}

std::uint64_t exchange::Order::getPrice() const
{
    return price_;
}

std::uint64_t exchange::Order::getInitialQuantity() const
{
    return initialQuantity_;
}

std::uint64_t exchange::Order::getRemainingQuantity() const
{
    return remainingQuantity_;
}

void exchange::Order::fill(std::uint64_t quantity)
{
    if (quantity == 0 || quantity > remainingQuantity_ )
        throw std::logic_error("Invalid fill quantity");

    remainingQuantity_ -= quantity;
}

bool exchange::Order::isFilled() const
{
    return remainingQuantity_ == 0;
}
