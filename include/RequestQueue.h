#pragma once


#include "Request.h"

#include <condition_variable>
#include <mutex>
#include <optional>
#include <queue>

namespace exchange {

class RequestQueue
{
private:
    std::queue<Request> requests_;
    std::mutex mutex_;
    std::condition_variable_any cv_;

public:
    void push(Request request);
    std::optional<Request> pop(std::stop_token stopToken);
};

} // namespace exchange
