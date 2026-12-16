#pragma once

#include <cstdint>

namespace exchange {

struct TradeInfo
{
    std::uint64_t orderID;
    std::uint64_t price;
    std::uint64_t quantity;
};

} // namespace exchange
