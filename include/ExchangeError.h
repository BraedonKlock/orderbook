#pragma once

namespace exchange {

enum class ExchangeError
{
    None,
    InvalidSide,
    InvalidPrice,
    InvalidQuantity,
    InvalidRequest,
    MarketNotFound
};

} // namespace exchange
