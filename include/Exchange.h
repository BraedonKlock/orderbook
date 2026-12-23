#pragma once

#include "ExchangeError.h"
#include "MatchingWorker.h"
#include "Request.h"
#include "Side.h"
#include "TradingPair.h"
#include "TradingPairHash.h"

#include <unordered_map>

namespace exchange {

class Exchange
{
private:
    std::unordered_map<TradingPair, MatchingWorking, TradingPairHash> markets_;

public:
    ExchangeError submitRequest(Request request);
    ExchangeError registerMarker(TradingPair pair);

    void start();
    void stop();
};

} // namespace exchange
