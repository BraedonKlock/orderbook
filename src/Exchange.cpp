#include "Exchange.h"

ExchangeError exchange::Exchange::submitRequest(Request request)
{

}

ExchangeError exchange::Exchange::registerMarket(TraidingPair pair)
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
