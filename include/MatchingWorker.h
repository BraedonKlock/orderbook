#pragma once

#include "ExchangeError.h"
#include "OrderBook.h"
#include "Request.h"
#include "RequestQueue.h"
#include "TradingPair.h"

#include <stop_token>
#include <thread>

namespace exchange {

class MatchingWorker
{
private:
    OrderBook orderBook_;
    RequestQueue queue_;
    std::jthread thread_;

    void run(std::stop_token stopToken);

public:
    explicit MatchingWorker(TradingPair pair, std::uint16_t marketID) : orderBook_{pair, marketID} {};
    
    ~MatchingWorker() = default;

    void start();
    void stop();
    ExchangeError submitRequest(Request request);
};

} // namespace exchange
