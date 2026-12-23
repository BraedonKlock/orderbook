#pragma once

#include <cstdint>

namespace exchange {

struct CancelOrderRequest
{
    std::uint64_t orderID;
};

} // namespace exchange
