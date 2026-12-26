#include "MatchingWorker.h"

void exchange::MatchingWorker::run()
{
    // Wait for a request.
    // Remove request from queue.
    // Execute request.
    // Repeat.
}

void exchange::MatchingWorker::start()
{
    thread_ = std::jthread{[this](std::stop_token stopToken)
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

exchange::ExchangeError exchange::MatchingWorker::SubmitRequest(Request request)
{
    // Put request into queue.
    // Notify sleeping matching thread.
}
