#include "Exchange.h"

int main()
{
    exchange::Exchange engine;

    exchange::TradingPair pair{
        exchange::Asset::XRP,
        exchange::Asset::USD
    };

    if (engine.registerMarket(pair) != exchange::ExchangeError::None)
        return 1;

    engine.start();

    engine.submitRequest(exchange::AddOrderRequest{
        pair,
        exchange::Side::Buy,
        100'000'000,
        500'000'000
    });

    engine.submitRequest(exchange::AddOrderRequest{
        pair,
        exchange::Side::Sell,
        100'000'000,
        300'000'000
    });

    engine.stop();

    return 0;
}
