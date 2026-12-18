# C++ Order Book — Phase 1 Design and Architecture

This document describes the Phase 1 order book architecture, public interfaces, matching behavior, concurrency model, and error-handling policy. All types are defined in the `exchange` namespace, with one header per type under `include/`.

### Order

```text
+-------------------------------------------------------------------------------------+
|                                        Order                                        |
+-------------------------------------------------------------------------------------+
| - const std::uint64_t orderID_                                                      |
| - const std::uint64_t price_                                                        |
| - const std::uint64_t initialQuantity_                                              |
| - std::uint64_t remainingQuantity_                                                  |
| - const Side side_                                                                  |
+-------------------------------------------------------------------------------------+
| + Order(std::uint64_t id, Side side, std::uint64_t price, std::uint64_t quantity)   |
| + std::uint64_t getOrderID() const                                                  |
| + Side getSide() const                                                              |
| + std::uint64_t getPrice() const                                                    |
| + std::uint64_t getInitialQuantity() const                                          |
| + std::uint64_t getRemainingQuantity() const                                        |
| + void fill(std::uint64_t quantity)                                                 |
| + bool isFilled() const                                                             |
+-------------------------------------------------------------------------------------+
```

`orderID_`, `price_`, `initialQuantity_`, and `side_` are `const`: they are fixed when the order is created, and the compiler enforces that no member function changes them. Only `remainingQuantity_` changes, through `fill()`. As a result, `Order` can be copied or moved into a new object but cannot be assigned to (`operator=` is deleted). Orders are stored in `std::list<Order>`, which does not require assignment of existing elements. Containers or algorithms that do assign (for example `std::vector<Order>` insert/erase or `std::sort`) are not used with `Order`.

### OrderBook

```text
+-------------------------------------------------------------------------------------+
|                                      OrderBook                                      |
+-------------------------------------------------------------------------------------+
| - std::map<std::uint64_t, std::list<Order>, std::greater<std::uint64_t>> bids_      |
| - std::map<std::uint64_t, std::list<Order>, std::less<std::uint64_t>> asks_         |
| - std::unordered_map<std::uint64_t, OrderLocation> orders_                          |
| - std::uint64_t nextOrderID_{1}                                                     |
| - std::mutex mutex_                                                                 |
+-------------------------------------------------------------------------------------+
| + OrderBook()                                                                       |
| + AddOrderResult addOrder(Side side, std::uint64_t price, std::uint64_t quantity)   |
| + bool cancelOrder(std::uint64_t orderID)                                           |
| - std::vector<Trade> matchOrders()                                                  |
+-------------------------------------------------------------------------------------+
```

### ExchangeError (enum)

```text
+--------------------------------------------------+
|              ExchangeError <<enum>>              |
+--------------------------------------------------+
| None                                             |
| InvalidSide                                      |
| InvalidPrice                                     |
| InvalidQuantity                                  |
+--------------------------------------------------+
```

`ExchangeError` represents expected submission failures. `None` indicates that the submission was accepted. An invalid `Side` value (for example, one created with an explicit cast) is rejected just like invalid price or quantity. The error enum is independent of operation-specific result structures.

### AddOrderResult

```text
+--------------------------------------------------+
|                  AddOrderResult                  |
+--------------------------------------------------+
| + std::optional<std::uint64_t> orderID           |
| + std::uint64_t remainingQuantity                |
| + std::vector<Trade> trades                      |
| + ExchangeError error{ExchangeError::None}        |
+--------------------------------------------------+
|                   (no methods)                   |
+--------------------------------------------------+
```

### OrderLocation (own header: `include/OrderLocation.h`)

`OrderLocation` is a standalone struct in its own header, not a nested struct of `OrderBook`. It is an internal indexing type used by `OrderBook::orders_`.

```text
+--------------------------------------------------+
|                  OrderLocation                   |
+--------------------------------------------------+
| + std::uint64_t price                            |
| + std::list<Order>::iterator iterator            |
| + Side side                                      |
+--------------------------------------------------+
|                   (no methods)                   |
+--------------------------------------------------+
```

### TradeInfo

```text
+--------------------------------------------------+
|                    TradeInfo                     |
+--------------------------------------------------+
| + std::uint64_t orderID                          |
| + std::uint64_t price                            |
| + std::uint64_t quantity                         |
+--------------------------------------------------+
|                   (no methods)                   |
+--------------------------------------------------+
```

### Trade

```text
+--------------------------------------------------+
|                      Trade                       |
+--------------------------------------------------+
| + TradeInfo bidTrade                             |
| + TradeInfo askTrade                             |
+--------------------------------------------------+
|                   (no methods)                   |
+--------------------------------------------------+
```

### Side (enum)

```text
+--------------------------------------------------+
|                  Side <<enum>>                   |
+--------------------------------------------------+
| Buy                                              |
| Sell                                             |
+--------------------------------------------------+
```

## Supporting types and containers

- `Side`: scoped enum with `Buy` and `Sell`.
- `ExchangeError`: scoped enum for expected operation failures (`None`, `InvalidSide`, `InvalidPrice`, `InvalidQuantity`).
- Order IDs, prices, and quantities are all `std::uint64_t`.
- `bids_`: `std::map<std::uint64_t, std::list<Order>, std::greater<std::uint64_t>>` — keyed by price, highest bid first.
- `asks_`: `std::map<std::uint64_t, std::list<Order>, std::less<std::uint64_t>>` — keyed by price, lowest ask first.
- `std::list<Order>::iterator`: non-owning iterator to an order within its price level, stored in `OrderLocation`.
- `orders_`: `std::unordered_map<std::uint64_t, OrderLocation>` — maps an order ID to its location; used to find live orders for cancellation.

## Responsibilities

| Type | Responsibility |
|---|---|
| `Order` | Represents one order, tracks remaining quantity, validates fills. |
| `OrderBook` | Owns bid/ask levels and order index; accepts, cancels, and matches orders using price-time priority. |
| `OrderLocation` | Records side, price, and list iterator for locating an active order. |
| `AddOrderResult` | Reports acceptance or rejection via an optional order ID, error code, remaining quantity immediately after matching, and any trades produced by submission. |
| `ExchangeError` | Identifies expected validation failures without throwing exceptions. |
| `TradeInfo` | Records one participating order's ID, limit price, and executed quantity. |
| `Trade` | Records the bid and ask sides of one execution. |

## Matching behavior

1. `addOrder` inserts an order at the back of the appropriate price-level list (FIFO within a price).
2. `matchOrders` compares the best bid and best ask while their prices cross.
3. Each execution fills the smaller remaining quantity and produces **one `Trade`** with two `TradeInfo` values.
4. Filled orders are removed from their lists and the ID index; empty price levels are removed.
5. `matchOrders` returns a `std::vector<Trade>`. An order may produce zero, one, or many trades.
6. `addOrder` validates `side`, `price`, and `quantity` before changing book state or assigning an ID. Invalid side, zero price, or zero quantity return `AddOrderResult` with the appropriate `ExchangeError`, rather than throwing.
7. A rejected submission has `orderID = std::nullopt`, `remainingQuantity = 0`, an empty `trades` vector, and a non-`None` `error`. No order ID is assigned and the book is unchanged.
8. An accepted submission has `error = ExchangeError::None` and an assigned `orderID`, even if it fills immediately and is removed from the active book. `remainingQuantity` is the unfilled quantity **immediately after this submission's matching**, not a live status value.
9. Accepted submissions may rest without trades, partially fill and rest, or fill completely. A subsequent cancellation of an already-filled order returns `false`.

### AddOrderResult outcomes

| Outcome | `orderID` | `remainingQuantity` | `trades` | `error` |
|---|---|---|---|---|
| Rejected | `std::nullopt` | `0` | Empty | `InvalidSide`, `InvalidPrice`, or `InvalidQuantity` |
| Accepted, resting | Assigned ID | Original quantity | Empty | `None` |
| Accepted, partially filled | Assigned ID | Unfilled quantity | Executions | `None` |
| Accepted, fully filled | Assigned ID | `0` | Executions | `None` |


## Planned multithreaded architecture — direct submission

Multiple producer threads call `OrderBook::addOrder()` or `OrderBook::cancelOrder()` **directly**. The `OrderBook` owns a `std::mutex` that protects its bid/ask levels, order index, ID counter, and matching operations. There is **no submission queue and no dedicated matching thread**.

```text
Producer Thread 1 ----\
Producer Thread 2 -----+--> OrderBook::addOrder() / cancelOrder()
Producer Thread 3 ----/                |
                                     v
                              Acquire book mutex
                                     |
                                     v
                            Update book / match
                                     |
                                     v
                              Release book mutex
```

### Synchronization and ordering

- `addOrder()` acquires the book's mutex before accessing or modifying shared state. It performs insertion and synchronous matching while holding the lock, then releases it automatically using RAII (`std::lock_guard<std::mutex>` is a suitable starting point).
- `cancelOrder()` acquires **the same mutex** before looking up or removing an order.
- Only one thread at a time can modify or match orders in a particular book. Different books can be processed concurrently if each has its own mutex.
- For simultaneous submissions, **mutex acquisition determines which call enters the critical section first**. Thread start time does not establish order priority. Within a price level, orders are matched FIFO in the sequence they were inserted.
- Keep the entire operation that modifies book state inside the protected critical section. Avoid exposing internal `Order&`, pointers, or iterators after unlocking.
- `matchOrders()` is private and is called while `addOrder()` already holds the mutex; it must **not** attempt to lock that same non-recursive mutex again.
- The `OrderBook` continues to own active `Order` objects directly in `std::list<Order>`. The order index holds non-owning iterators; `std::shared_ptr<Order>` is unnecessary.
- A returned `Trade` vector is a value that callers can safely use after the mutex is released. `addOrder()` returns `AddOrderResult` by value with the optional assigned ID, remaining quantity at submission completion, and trades.


## Error handling and logging policy

### Expected operational failures: return results

- `OrderBook::addOrder()` checks its arguments regardless of whether the caller is `main.cpp`, a benchmark, a test, or a future API server. The exchange library enforces its own invariants; a future website may also validate request formatting and user permissions.
- Invalid submissions return `AddOrderResult` with a specific `ExchangeError`; they do **not** throw. `AddOrderResult` retains the assigned ID, remaining quantity, and generated trades for successful submissions.
- `OrderBook::cancelOrder()` continues to return `false` if an order is not found. The cancellation interface does not currently distinguish among failure reasons.
- Callers inspect `result.error`. The Phase 1 executable maps error codes to console diagnostics using a `switch`; an HTTP API adapter can map the same codes to HTTP responses (for example, HTTP 400). The order book itself does not print messages or depend on HTTP.
- Rejected orders are expected events, not fatal application errors. Rejected submissions are excluded from the fatal-error log; a separate rejection or audit log is outside Phase 1 scope.

Example: error handling in the Phase 1 executable:

```cpp
auto result = book.addOrder(exchange::Side::Buy, 100, 0);
if (result.error != exchange::ExchangeError::None)
{
    switch (result.error)
    {
        case exchange::ExchangeError::InvalidSide:
            std::cerr << "Order rejected: invalid side\n";
            break;
        case exchange::ExchangeError::InvalidPrice:
            std::cerr << "Order rejected: invalid price\n";
            break;
        case exchange::ExchangeError::InvalidQuantity:
            std::cerr << "Order rejected: invalid quantity\n";
            break;
        case exchange::ExchangeError::None:
            break;
    }
}
```

### Unexpected internal failures: exceptions and safe shutdown

- `Order::fill(quantity)` requires `quantity > 0` and `quantity <= remainingQuantity_`. A violation indicates a matching-engine programming error and throws `std::logic_error`; it is not represented by `ExchangeError`.
- `matchOrders()` and `addOrder()` do not catch and silently ignore internal exceptions. Exceptions propagate to an application or worker-thread boundary.
- The application catches unexpected exceptions, records a diagnostic in `errors.log`, and stops processing if order-book consistency cannot be guaranteed. Because matching may have partially modified state, Phase 1 does **not** attempt to continue after an unexpected matching exception; no rollback mechanism is planned.
- Each producer thread catches exceptions at its thread entry boundary. A fatal matching error must trigger coordinated shutdown so other producers cannot keep modifying the affected book. Merely setting an atomic flag without coordinating in-flight submissions is insufficient.
- Mutexes held through RAII (`std::lock_guard`) are released during exception unwinding, but unlocking does not guarantee that partially modified book state is consistent.

### File logging

- An application-level logger appends unexpected errors to `errors.log`. Logging is performed by the application boundary, not by `Order` or `OrderBook`. Entries include a timestamp, severity, and relevant diagnostic context when available.
- Concurrent logger calls are synchronized with a mutex. Logging failures are reported to `std::cerr` when possible.
- The exchange library is independent of the user interface and logging mechanism. Phase 1 submits orders from `main.cpp`. A future API server can use the same public order-book interface without changing validation, result types, or exception contracts.
