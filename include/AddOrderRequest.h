#pragma once

#include "Side.h"
#include "TradingPair.h"

#include <cstdint>

namespace exchange {

struct AddOrderRequest
{
    TradingPair pair;
    Side side;
    std::uint64_t price;
    std::uint64_t quantity;
};

} // namespace exchange
