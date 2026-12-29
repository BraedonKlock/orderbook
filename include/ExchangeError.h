#pragma once

namespace exchange {

enum class ExchangeError
{
    None,
    InvalidSide,
    InvalidPrice,
    InvalidQuantity,
    InvalidRequest,
    InvalidTradingPair,
    MarketAlreadyExists,
    MarketIDExhausted,
    MarketNotFound
};

} // namespace exchange
