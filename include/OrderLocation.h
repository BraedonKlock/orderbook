#pragma once

#include "Order.h"
#include "Side.h"

#include <cstdint>
#include <list>

namespace exchange {

struct OrderLocation
{
    std::uint64_t price;
    std::list<Order>::iterator iterator;
    Side side;
};

} // namespace exchange
