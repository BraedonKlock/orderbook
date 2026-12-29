#pragma once

#include "Asset.h"

namespace exchange {

struct TradingPair
{
    Asset base;
    Asset quote;

    bool operator==(const TradingPair&) const = default;
};

} // namespace exchange
