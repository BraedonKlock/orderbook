#pragma once

namespace exchange {

enum class ExchangeError
{
    None,
    InvalidSide,
    InvalidPrice,
    InvalidQuantity
};

} // namespace exchange
