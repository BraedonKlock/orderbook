#pragma once


#include "Request.h"

#include <condition_variable>
#include <mutex>
#include <queue>

namespace exchange {

class RequestQueue
{
private:
    std::queue<Request> requests_;
    std::mutex mutex_;
    std::condition_variable_any cv_;
};

} // namespace exchange
