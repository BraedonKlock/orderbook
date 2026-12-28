#include "MatchingWorker.h"

void exchange::MatchingWorker::run()
{
    // 1. Wait until a request is available or shutdown is requested.
    // 2. Remove the next request from the queue.
    // 3. Determine the request type.
    // 4. Execute the corresponding OrderBook function.
    // 5. Return or publish the execution result.
    // 6. Repeat until shutdown is requested and the queue is empty.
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
    // Put request into queue.
    // Notify sleeping matching thread.
}
