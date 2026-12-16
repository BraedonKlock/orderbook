# C++ Order Book — Phase 1 Design

All types live in namespace `exchange`, one header per type under `include/`.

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

`orderID_`, `price_`, `initialQuantity_`, and `side_` are `const`: they are fixed when the order is created, and the compiler enforces that no member function changes them. Only `remainingQuantity_` changes, through `fill()`. As a result, `Order` can be copied or moved into a new object but cannot be assigned to (`operator=` is deleted). This is intentional: orders only live in `std::list<Order>`, which never assigns elements. Containers or algorithms that do assign (for example `std::vector<Order>` insert/erase or `std::sort`) are not used with `Order`.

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

### AddOrderResult

```text
+--------------------------------------------------+
|                  AddOrderResult                  |
+--------------------------------------------------+
| + std::optional<std::uint64_t> orderID           |
| + std::uint64_t remainingQuantity                |
| + std::vector<Trade> trades                      |
+--------------------------------------------------+
|                   (no methods)                   |
+--------------------------------------------------+
```

### OrderLocation (own header: `include/OrderLocation.h`)

`OrderLocation` is a standalone struct in its own header, not a nested struct of `OrderBook`. It exists only for `OrderBook`'s order index (`orders_`); no other code should construct or hold one.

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
| `AddOrderResult` | Reports acceptance or rejection via an optional order ID, the remaining quantity immediately after matching, and any trades produced by submission. |
| `TradeInfo` | Records one participating order's ID, limit price, and executed quantity. |
| `Trade` | Records the bid and ask sides of one execution. |

## Matching behavior

1. `addOrder` inserts an order at the back of the appropriate price-level list (FIFO within a price).
2. `matchOrders` compares the best bid and best ask while their prices cross.
3. Each execution fills the smaller remaining quantity and produces **one `Trade`** with two `TradeInfo` values.
4. Filled orders are removed from their lists and the ID index; empty price levels are removed.
5. `matchOrders` returns a `std::vector<Trade>`. An order may produce zero, one, or many trades.
6. `addOrder` returns `AddOrderResult` for both accepted and rejected submissions; ordinary validation failures (such as zero price or quantity) return a rejected result rather than throwing.
7. A rejected submission has `orderID = std::nullopt`, `remainingQuantity = 0`, and an empty `trades` vector. No order ID is assigned and the book is unchanged.
8. An accepted submission has an assigned `orderID`, even if it fills immediately and is removed from the active book. `remainingQuantity` is the unfilled quantity **immediately after this submission's matching**, not a live status value.
9. Accepted submissions may rest without trades, partially fill and rest, or fill completely. A subsequent cancellation of an already-filled order returns `false`.

### AddOrderResult outcomes

| Outcome | `orderID` | `remainingQuantity` | `trades` |
|---|---|---|---|
| Rejected | `std::nullopt` | `0` | Empty |
| Accepted, resting | Assigned ID | Original quantity | Empty |
| Accepted, partially filled | Assigned ID | Unfilled quantity | Executions |
| Accepted, fully filled | Assigned ID | `0` | Executions |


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
