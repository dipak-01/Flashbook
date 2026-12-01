# FlashBook

A lightweight, low-latency C++20 limit order book and matching engine built for deterministic price-time priority execution, synthetic workload benchmarking, and iterative performance optimization.

## Build & Test

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

## Architecture (Current: Phase 3)

- **Integer tick pricing**: `Price` is represented as `int64_t` ticks to eliminate floating-point precision issues.
- **Order Book (`OrderBook`)**:
  - `bids_`: `std::map<Price, std::list<Order>, std::greater<Price>>` (highest bid first).
  - `asks_`: `std::map<Price, std::list<Order>, std::less<Price>>` (lowest ask first).
  - `order_index_`: `std::unordered_map<OrderId, OrderLocation>` for $O(1)$ lookup and cancellation by `OrderId`.
- **Matching Engine (`MatchingEngine`)**:
  - Deterministic price-time priority (FIFO per price level).
  - Supports Limit and Market orders, partial fills, and $O(1)$ cancellations.

## Development Roadmap

- [x] **Phase 1:** Core data structures, CMake setup, and baseline `OrderBook` insertion
- [x] **Phase 2:** Matching engine, price-time priority, and partial fills
- [x] **Phase 3:** Order cancellations and market orders
- [x] **Phase 4:** Comprehensive unit tests and edge cases
- [ ] **Phase 5:** Synthetic workload generation and benchmarking
- [ ] **Phase 6:** Profiling (`perf`) and low-latency optimizations
- [ ] **Phase 7:** Concurrency and lock-free SPSC ring buffer
- [ ] **Phase 8:** Architecture documentation, benchmark results, and trade-offs
