#pragma once

#include "AddOrderRequest.h"
#include "CancelOrderRequest.h"

#include <variant>

namespace exchange {

using Request = std::variant<
    AddOrderRequest,
    CancelOrderRequest
>;

} // namespace exchange
