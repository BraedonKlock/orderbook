#pragma once

#include "OrderBook.h"
#include "RequestQueue.h"
#include "TradingPair.h"

#include <thread>

namespace exchange {

class MatchingWorker
{
private:
    OrderBook orderBook_;
    RequestQueue queue_;
    std::thread thread_;

    void run();

public:
    explicit MatchingWorker(TradingPair pair) : orderBook_{pair} {};
    
    ~MatchingWorker()
    {
        stop()
    };

    void start();
    void stop();
};

} // namespace exchange
