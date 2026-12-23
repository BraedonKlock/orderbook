#pragma once

#include "Asset.h"

namespace exchange {

struct TradingPair
{
    Asset base;
    Asset Quote;
};

} // namespace exchange
