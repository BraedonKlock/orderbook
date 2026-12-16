#pragma once

#include "Side.h"

#include <cstdint>

namespace exchange {

class Order
{
private:
    const std::uint64_t orderID_;
    const std::uint64_t price_;
    const std::uint64_t initialQuantity_;
    std::uint64_t remainingQuantity_;
    const Side side_;

public:
    Order(std::uint64_t id, Side side, std::uint64_t price, std::uint64_t quantity)
        : orderID_(id),
          price_(price),
          initialQuantity_(quantity),
          remainingQuantity_(quantity),
          side_(side)
    {
    }

    std::uint64_t getOrderID() const;
    Side getSide() const;
    std::uint64_t getPrice() const;
    std::uint64_t getInitialQuantity() const;
    std::uint64_t getRemainingQuantity() const;
    void fill(std::uint64_t quantity);
    bool isFilled() const;
};

} // namespace exchange
