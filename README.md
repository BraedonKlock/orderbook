# C++ Order Book — Phase 1 Design

### Order

```text
+------------------------------------------------------------------------------------------------+
|                                             Order                                              |
+------------------------------------------------------------------------------------------------+
| - std::uint64_t orderId_                                                                       |
| - std::uint64_t price_                                                                         |
| - std::uint64_t initialQuantity_                                                               |
| - std::uint64_t remainingQuantity_                                                             |
| - Side side_                                                                                   |
+------------------------------------------------------------------------------------------------+
| + Order(std::uint64_t id, Side side, std::uint64_t price, std::uint64_t quantity)              |
| + std::uint64_t GetOrderId()                                                                   |
| + Side GetSide()                                                                               |
| + std::uint64_t GetPrice()                                                                     |
| + std::uint64_t GetInitialQuantity()                                                           |
| + std::uint64_t GetRemainingQuantity()                                                         |
| + void Fill(std::uint64_t quantity)                                                            |
| + bool IsFilled()                                                                              |
+------------------------------------------------------------------------------------------------+
```

### OrderBook

```text
+------------------------------------------------------------------------------------------------------------+
|                                                 OrderBook                                                  |
+------------------------------------------------------------------------------------------------------------+
| - std::map<std::uint64_t, std::list<Order>, std::greater<std::uint64_t>> bids_                             |
| - std::map<std::uint64_t, std::list<Order>, std::less<std::uint64_t>> asks_                                |
| - std::unordered_map<std::uint64_t, OrderLocation> orders_                                                 |
| - std::uint64_t nextOrderId_                                                                               |
| - std::mutex mutex_                                                                                        |
+------------------------------------------------------------------------------------------------------------+
| + AddOrderResult AddOrder(Side side, std::uint64_t price, std::uint64_t quantity)                          |
| + bool CancelOrder(std::uint64_t orderId)                                                                  |
| - std::vector<Trade> MatchOrders()                                                                         |
+------------------------------------------------------------------------------------------------------------+
```

### AddOrderResult

```text
+--------------------------------------------------+
|                  AddOrderResult                  |
+--------------------------------------------------+
| + std::vector<Trade> trades                      |
| + std::optional<std::uint64_t> orderId           |
| + std::uint64_t remainingQuantity                |
+--------------------------------------------------+
|                   (no methods)                   |
+--------------------------------------------------+
```

### OrderLocation (struct in OrderLocation.h)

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
| + std::uint64_t orderId                          |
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
| + TradeInfo bidTrade_                            |
| + TradeInfo askTrade_                            |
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

## Member layout and alignment

- In `Order`, group the four `std::uint64_t` fields before `Side` to avoid padding between the enum and subsequent 8-byte-aligned fields. Assuming a 4-byte `Side` and 8-byte alignment, this typically reduces `sizeof(Order)` from **40 to 40 bytes**: the original layout had 4 bytes of internal padding; the reordered layout has 4 bytes of tail padding. **So reordering does not reduce the size of `Order` on that common ABI**, although it groups like-aligned fields.
- In `OrderLocation`, placing `Side` last similarly moves padding to the end. On a typical 64-bit ABI with an 8-byte list iterator and 4-byte `Side`, its size remains **24 bytes**.
- `TradeInfo` and `Trade` already consist of uniformly aligned members, so no reordering is needed.
- `AddOrderResult` places the vector first, then the optional ID and quantity. Its exact size and padding depend on the standard library and ABI; this order is not guaranteed to be smaller than alternatives.
- `OrderBook` contains standard-library containers and a mutex whose sizes and alignment are implementation-dependent. Leave their order based on readability unless measurements justify a change; the objects stored in maps and lists are separately allocated.
- **Verify rather than assume:** use `sizeof`, `alignof`, and, for standard-layout types, `offsetof` on your compiler and target platform. Member initialization follows **declaration order**, not constructor initializer-list order, so update initializer lists if you reorder fields.

## Supporting types and containers

- `OrderId`, `Price`, `Quantity`: aliases for `std::uint64_t`.
- `Side`: enum with `Buy` and `Sell`.
- `Trades`: `std::vector<Trade>`.
- `BidLevels`: `std::map<Price, std::list<Order>, std::greater<Price>>` — highest bid first.
- `AskLevels`: `std::map<Price, std::list<Order>, std::less<Price>>` — lowest ask first.
- `OrderIterator`: iterator into the order list at a price level.
- `OrderIndex`: `std::unordered_map<OrderId, OrderLocation>` — locates live orders for cancellation.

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

1. `AddOrder` inserts an order at the back of the appropriate price-level list (FIFO within a price).
2. `MatchOrders` compares the best bid and best ask while their prices cross.
3. Each execution fills the smaller remaining quantity and produces **one `Trade`** with two `TradeInfo` values.
4. Filled orders are removed from their lists and the ID index; empty price levels are removed.
5. `MatchOrders` returns a `Trades` vector. An order may produce zero, one, or many trades.
6. `AddOrder` returns `AddOrderResult` for both accepted and rejected submissions; ordinary validation failures (such as zero price or quantity) return a rejected result rather than throwing.
7. A rejected submission has `orderId = std::nullopt`, `remainingQuantity = 0`, and an empty `trades` vector. No order ID is assigned and the book is unchanged.
8. An accepted submission has an assigned `orderId`, even if it fills immediately and is removed from the active book. `remainingQuantity` is the unfilled quantity **immediately after this submission's matching**, not a live status value.
9. Accepted submissions may rest without trades, partially fill and rest, or fill completely. A subsequent cancellation of an already-filled order returns `false`.

### AddOrderResult outcomes

| Outcome | `orderId` | `remainingQuantity` | `trades` |
|---|---|---|---|
| Rejected | `std::nullopt` | `0` | Empty |
| Accepted, resting | Assigned ID | Original quantity | Empty |
| Accepted, partially filled | Assigned ID | Unfilled quantity | Executions |
| Accepted, fully filled | Assigned ID | `0` | Executions |


## Planned multithreaded architecture — direct submission

Multiple producer threads call `OrderBook::AddOrder()` or `OrderBook::CancelOrder()` **directly**. The `OrderBook` owns a `std::mutex` that protects its bid/ask levels, order index, ID counter, and matching operations. There is **no submission queue and no dedicated matching thread**.

```text
Producer Thread 1 ----\
Producer Thread 2 -----+--> OrderBook::AddOrder() / CancelOrder()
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

- `AddOrder()` acquires the book's mutex before accessing or modifying shared state. It performs insertion and synchronous matching while holding the lock, then releases it automatically using RAII (`std::lock_guard<std::mutex>` is a suitable starting point).
- `CancelOrder()` acquires **the same mutex** before looking up or removing an order.
- Only one thread at a time can modify or match orders in a particular book. Different books can be processed concurrently if each has its own mutex.
- For simultaneous submissions, **mutex acquisition determines which call enters the critical section first**. Thread start time does not establish order priority. Within a price level, orders are matched FIFO in the sequence they were inserted.
- Keep the entire operation that modifies book state inside the protected critical section. Avoid exposing internal `Order&`, pointers, or iterators after unlocking.
- `MatchOrders()` is private and is called while `AddOrder()` already holds the mutex; it must **not** attempt to lock that same non-recursive mutex again.
- The `OrderBook` continues to own active `Order` objects directly in `std::list<Order>`. The order index holds non-owning iterators; `std::shared_ptr<Order>` is unnecessary.
- A returned `Trade` vector is a value that callers can safely use after the mutex is released. `AddOrder()` returns `AddOrderResult` by value with the optional assigned ID, remaining quantity at submission completion, and trades.
