#include "AddOrderResult.h"
#include "ExchangeError.h"
#include "OrderBook.h"
#include "Side.h"

#include <exception>
#include <fstream>
#include <iostream>

int main()
{
    std::ofstream errorLog{"errors.log", std::ios::app};

    if (!errorLog)
    {
        std::cerr << "Failed to open errors.log\n";
        return 1;
    }

    try
    {
        exchange::OrderBook book{};

        // Submit a buy order
        auto result{book.addOrder(exchange::Side::Buy, 100, 50)};

        // Handle expected errors
        if (result.error != exchange::ExchangeError::None)
        {
            switch (result.error)
            {
                case exchange::ExchangeError::InvalidSide:
                    std::cerr << "Order rejected: Invalid side\n";
                    break;

                case exchange::ExchangeError::InvalidPrice:
                    std::cerr << "Order rejected: Invalid price\n";
                    break;

                case exchange::ExchangeError::InvalidQuantity:
                    std::cerr << "Order rejected: Invalid quantity\n";
                    break;

                case exchange::ExchangeError::None:
                    break;
            }
        }
        else
        {
            std::cout << "Order accepted. ID: "
                      << *result.orderID << '\n';

            std::cout << "Remaining quantity: "
                      << result.remainingQuantity << '\n';

            std::cout << "Trades executed: "
                      << result.trades.size() << '\n';
        }
    }
    catch (const std::exception& e)
    {
        errorLog << "FATAL: " << e.what() << '\n';
        errorLog.flush();

        std::cerr << "Fatal exchange error: "
                  << e.what() << '\n';

        return 1;
    }

    return 0;
}
