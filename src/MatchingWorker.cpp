#include "MatchingWorker.h"

void exchange::MatchingWorker::run(std::stop_token stopToken)
{
    while (true)
    {
        auto request{queue_.pop(stopToken)};

        if (!request.has_value())
            break;

        if (std::holds_alternative<AddOrderRequest>(*request))
        {
            const auto& addRequest{std::get<AddOrderRequest>(*request)};

            auto result{orderBook_.addOrder(addRequest.side, addRequest.price, addRequest.quantity)};

            // TODO: handle result
        }
        else if (std::holds_alternative<CancelOrderRequest>(*request))
        {
            const auto& cancelRequest{std::get<CancelOrderRequest>(*request)};

            [[maybe_unused]] auto result{orderBook_.cancelOrder(cancelRequest.orderID)};

            // TODO: handle result
        }
    }
}

void exchange::MatchingWorker::start()
{
    thread_ = std::jthread
    {
        [this](std::stop_token stopToken)
        {
            run(stopToken);
        }
    };
}

void exchange::MatchingWorker::stop()
{
    if (thread_.joinable())
    {
        thread_.request_stop();
        thread_.join();
    }
}

exchange::ExchangeError exchange::MatchingWorker::submitRequest(Request request)
{
    queue_.push(std::move(request));

    return ExchangeError::None;
}
