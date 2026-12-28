#include "Exchange.h"

exchange::ExchangeError exchange::Exchange::submitRequest(Request request)
{
    // 1. Determine the request type.
    // 2. Identify the target market using the trading pair or order ID.
    // 3. Locate the corresponding MatchingWorker.
    // 4. Submit the request to the MatchingWorker.
    // 5. Return the request acceptance result.
}

exchagne::ExchangeError exchange::Exchange::registerMarket(TraidingPair pair)
{

}

void exchange::Exchange::start()
{
    for (auto& [pair, worker] : markets_)
        worker.start();
}

void exchange::Exchange::stop()
{
    for (auto& [pair, worker] : markets_)
        worker.stop();
}
