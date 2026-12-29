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
    std::uint32_t nextMarketID_{1};
    std::unordered_map<TradingPair, MatchingWorking, TradingPairHash> markets_;
    std::unordered_map<std::uint16_t, MatchingWorker*> marketIDs_;

public:
    ExchangeError submitRequest(Request request);
    ExchangeError registerMarket(TradingPair pair);

    void start();
    void stop();
};

} // namespace exchange
