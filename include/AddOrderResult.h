#pragma once

#include "ExchangeError.h"
#include "Trade.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace exchange {

struct AddOrderResult
{
    std::optional<std::uint64_t> orderID;
    std::uint64_t remainingQuantity;
    std::vector<Trade> trades;
    exchange::ExchangeError error;
};

} // namespace exchange
