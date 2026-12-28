#include "RequestQueue.h"

void exchange::RequestQueue::push(Request request)
{
    {
        std::lock_guard lock{mutex_};
        requests_.push(std::move(request));
    } // lock releases mutex
    cv_.notify_one();
}

std::optional<exchange::Request> exchange::RequestQueue::pop(std::stop_token stopToken)
{
    std::unique_lock lock{mutex_};

    cv_.wait(lock, stopToken, [this]()
    {
        return !requests_.empty();
    });

    if (requests_.empty())
        return std::nullopt;

    auto request{std::move(requests_.front())};
    requests_.pop();

    return request;
}
