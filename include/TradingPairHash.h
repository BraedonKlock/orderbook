#pragma once

#include "TradingPair.h"

#include <cstddef>

namespace exchange {

struct TradingPairHash
{
    std::size_t operator()(const TradingPair& pair) const noexcept
    {
        auto base{std:static_cast<std::size_t>(pair.base)};        
        auto quote{std:static_cast<std::size_t>(pair.quote)};
        
        return (base << 16) | quote;
    }
};

} // namespace exchange
