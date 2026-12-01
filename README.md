# FlashBook

A lightweight, low-latency C++20 limit order book and matching engine built for deterministic price-time priority execution, synthetic workload benchmarking, and iterative performance optimization.

## Build & Test

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Run the synthetic benchmark suite and optionally export CSV:

```bash
./build/flashbook_bench --csv benchmarks/comparison_results.csv
python3 scripts/plot_benchmarks.py --csv benchmarks/comparison_results.csv
```

## Architecture

### Core Components
- **Integer Tick Pricing (`include/flashbook/types.hpp`)**: `Price` is represented as `int64_t` ticks to eliminate floating-point rounding errors.
- **Baseline Engine (`MatchingEngine` + `OrderBook`)**:
  - `bids_`: `std::map<Price, std::list<Order>, std::greater<Price>>` (highest bid first).
  - `asks_`: `std::map<Price, std::list<Order>, std::less<Price>>` (lowest ask first).
  - `order_index_`: `std::unordered_map<OrderId, OrderLocation>` for $O(1)$ average lookup and cancellation.
- **Optimized Engine (`FastMatchingEngine`)**:
  - **Slab-allocated `OrderNode` pool** with an $O(1)$ intrusive free list, eliminating per-order heap allocations on insert, fill, and cancel.
  - **Intrusive doubly-linked FIFO queues** per price level with cached `total_volume` ($O(1)$ `volume_at()`).
  - **Open-addressing `FlatOrderIndex`** (power-of-two table with SplitMix64 hashing) replacing `std::unordered_map`.
  - **Zero-allocation trade output** via caller-owned `std::vector<Trade>&` buffer.
- **Lock-Free Concurrency (`SPSCRingBuffer` & `ConcurrentPipeline`)**:
  - Cache-line-padded (`alignas(64)`) Single-Producer Single-Consumer ring buffer with acquire/release atomics to prevent false sharing.
  - 3-stage pipeline: `Producer -> [Command SPSC] -> FastMatchingEngine -> [Trade SPSC] -> Consumer`.

## Measured Benchmark Results (Release, `-O3`)

Measured on this machine using `./build/flashbook_bench --csv benchmarks/comparison_results.csv`:

| Scenario | Events | Baseline Ops/s | Optimized Ops/s | Baseline p99 (ns) | Optimized p99 (ns) | Baseline p99.9 (ns) | Optimized p99.9 (ns) |
|---|---:|---:|---:|---:|---:|---:|---:|
| `100k_balanced` | 100,000 | 4,005,189 | **5,340,852** | 1,322 | **652** | 4,809 | **2,074** |
| `500k_balanced` | 500,000 | 2,673,799 | **3,938,432** | 1,994 | **1,092** | 4,499 | **2,665** |
| `1M_balanced` | 1,000,000 | 2,721,002 | **3,284,399** | 1,934 | **1,263** | 4,669 | **2,865** |
| `500k_buy_heavy_70_30` | 500,000 | 2,485,803 | **3,205,559** | 1,804 | **1,272** | 3,887 | **2,775** |
| `500k_high_cancel_40pct` | 500,000 | **4,225,747** | 3,329,726 | **1,152** | 1,362 | 3,146 | **3,116** |
| `500k_deep_book_500ticks` | 500,000 | 2,548,163 | **3,375,759** | 2,595 | **1,333** | 6,151 | **3,056** |

### Performance Trade-offs Observed
- **Tail Latency & Throughput**: Eliminating `std::list` and `std::unordered_map` per-order allocations plus returning trades in a reusable buffer cuts `p99` and `p99.9` latency by ~35–57% across balanced, skewed, and deep-book workloads.
- **High-Cancellation Tombstones**: In `500k_high_cancel_40pct`, `FlatOrderIndex` uses lazy tombstones on `erase()`, which lengthens linear-probing chains under heavy churn until the next rehash, whereas `std::unordered_map` unlinks nodes immediately. Adding periodic tombstone compaction or backward-shift deletion is a natural next step.

## Development Roadmap

- [x] **Phase 1:** Core data structures, CMake setup, and baseline `OrderBook` insertion
- [x] **Phase 2:** Matching engine, price-time priority, and partial fills
- [x] **Phase 3:** Order cancellations and market orders
- [x] **Phase 4:** Comprehensive unit tests and edge cases
- [x] **Phase 5:** Synthetic workload generation and benchmarking
- [x] **Phase 6:** Profiling and low-latency optimizations (`FastMatchingEngine`)
- [x] **Phase 7:** Concurrency and lock-free SPSC ring buffer (`ConcurrentPipeline`)
- [x] **Phase 8:** Architecture documentation, benchmark results, and trade-offs
