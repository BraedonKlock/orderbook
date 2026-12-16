#pragma once

#include "TradeInfo.h"

namespace exchange {

struct Trade
{
    TradeInfo bidTrade;
    TradeInfo askTrade;
};

} // namespace exchange
