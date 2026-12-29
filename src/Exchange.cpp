#include "Exchange.h"

#include <limits>

exchange::ExchangeError exchange::Exchange::submitRequest(Request request)
{
    if (std::holds_alternative<AddOrderRequest>(request))
    {
        const auto& addRequest{std::get<AddOrderRequest>(request)};

        auto market{markets_.find(addRequest.pair)};

        if (market == markets_.end())
            return ExchangeError::MarketNotFound;

        return market->second.submitRequest(std::move(request));
    }
    else if (std::holds_alternative<CancelOrderRequest>(request))
    {
        const auto& cancelRequest{std::get<CancelOrderRequest>(request)};

        auto marketID{static_cast<std::uint16_t>(cancelRequest.orderID >> 48)};

        auto market{marketIDs_.find(marketID)};

        if (market == marketIDs_.end())
            return ExchangeError::MarketNotFound;

        return market->second->submitRequest(std::move(request));
    }
    return ExchangeError::InvalidRequest;
}

exchange::ExchangeError exchange::Exchange::registerMarket(TradingPair pair)
{
    if (pair.base == pair.quote)
        return ExchangeError::InvalidTradingPair;

    if (markets_.contains(pair))
        return ExchangeError::MarketAlreadyExists;

    if (markets_.contains(TradingPair{pair.quote, pair.base}))
        return ExchangeError::MarketAlreadyExists;

    if (nextMarketID_ > std::numeric_limits<std::uint16_t>::max())
        return ExchangeError::MarketIDExhausted;

    auto marketID{static_cast<std::uint16_t>(nextMarketID_)};

    auto [iterator, inserted]{
        markets_.try_emplace(pair, pair, marketID)
    };

    if (!inserted)
        return ExchangeError::MarketAlreadyExists;

    marketIDs_.emplace(marketID, &iterator->second);

    ++nextMarketID_;

    return ExchangeError::None;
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
