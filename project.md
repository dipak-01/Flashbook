Paste this directly into Claude Code. It instructs Claude to build the project incrementally rather than generating the entire codebase in one response.

# Build FlashBook — Low-Latency C++ Order Book & Matching Engine

Act as a senior C++ engineer specializing in low-latency systems and High-Frequency Trading (HFT).

I want to build **FlashBook**, a lightweight exchange order book and matching engine in C++20, aimed at demonstrating skills relevant to C++ Developer / Low-Latency Engineer roles at HFT and proprietary trading firms.

## 1. Project objective

Build a simplified exchange matching engine that:

- Accepts buy and sell orders.
- Maintains bid and ask order books.
- Matches compatible orders using price-time priority.
- Supports limit orders, market orders, partial fills and cancellations.
- Generates trade execution events.
- Measures throughput and processing latency.

Use synthetic orders. No real exchange or broker integration is required.

## 2. Technology stack

- C++20 — core implementation.
- STL — data structures and algorithms.
- CMake — build system.
- GoogleTest — unit testing.
- Google Benchmark — performance benchmarking.
- `std::chrono` — latency measurement.
- `std::thread`, `std::atomic` — concurrency.
- Linux `perf` — profiling.
- Python + Matplotlib — benchmark visualization.

Avoid unnecessary databases, web dashboards, frontend frameworks or Kubernetes.

## 3. Core functionality

Implement:

1. Order management with unique order IDs.
2. Separate buy and sell order books.
3. Price-time priority matching.
4. Limit and market orders.
5. Partial order execution.
6. Order cancellation.
7. Trade event generation.
8. Correct remaining quantity updates.

**Important:** Use integer price units (ticks) rather than `double` for price representation to avoid floating-point precision problems.

## 4. Low-latency engineering

Start with a correct baseline implementation. Then profile and optimize it.

Explore:

- Efficient order lookup using `std::unordered_map`.
- Suitable containers for price levels and FIFO order queues.
- Memory pooling to reduce dynamic allocations.
- Cache-friendly data structures.
- Avoiding unnecessary copies and allocations.
- SPSC (Single-Producer, Single-Consumer) ring buffer for event communication.
- Multithreaded order generation and event processing.

Do not introduce complexity before benchmarking the baseline.

## 5. Benchmarking

Create a synthetic order generator and benchmark:

- 100K, 500K and 1M orders.
- Different buy/sell distributions.
- Different cancellation ratios.
- Different order-book sizes.
- Sustained workloads.

Measure:

- Orders processed per second.
- p50 latency.
- p99 latency.
- p99.9 latency.
- Memory usage.
- Allocations per order, where practical.

Compare baseline and optimized implementations. Use Linux `perf` to investigate CPU hotspots, cache misses and branch mispredictions.

Never fabricate benchmark results. All reported numbers must come from actual execution.

## 6. Optional AI extension

Only after the core engine and benchmarks are complete, consider an asynchronous Python Isolation Forest anomaly detector for unusual order-flow patterns, such as:

- Unusually large orders.
- Abnormal cancellation rates.
- Unusual order-to-trade ratios.

The AI component must never block the matching engine's critical path.

## 7. Suggested repository structure

FlashBook/

- include/ — order, order_book, matching_engine, trade and ring_buffer headers
- src/ — core implementations and main entry point
- tests/ — unit and correctness tests
- benchmarks/ — throughput and latency benchmarks
- scripts/ — benchmark visualization
- ai/ — optional anomaly detection
- CMakeLists.txt
- README.md

Adjust this structure if a simpler or more maintainable design is appropriate.

## 8. Development approach

Build the project incrementally in these phases:

**Phase 1:** Define data structures and implement the order book.

**Phase 2:** Implement matching logic, price-time priority and partial fills.

**Phase 3:** Implement cancellations and market orders.

**Phase 4:** Write comprehensive unit tests, including edge cases.

**Phase 5:** Build synthetic workload generation and benchmarking.

**Phase 6:** Profile and optimize the implementation.

**Phase 7:** Introduce concurrency and an SPSC ring buffer.

**Phase 8:** Document architecture, benchmark results and performance trade-offs.

## 9. Engineering requirements

- Write clean, modular, production-style C++.
- Use RAII and appropriate ownership semantics.
- Prefer predictable memory behavior.
- Avoid premature optimization.
- Keep the matching engine deterministic.
- Separate matching logic from benchmarking and event reporting.
- Handle invalid orders and edge cases safely.
- Add comments where implementation decisions are non-obvious.
- Use tests to verify correctness after every significant change.

## 10. How I want you to work

Do NOT generate the entire project in one response.

Instead:

1. Inspect the existing repository before making changes.
2. Propose a concise architecture and implementation plan.
3. Implement one phase at a time.
4. Create and modify actual project files rather than dumping large code blocks into the chat.
5. Build and run tests after each phase.
6. Explain important design decisions briefly.
7. Keep responses concise and avoid printing entire source files unnecessarily.
8. Do not move to the next phase until the current phase builds and its tests pass.
9. Maintain a TODO list and update the README as the project progresses.
10. Never claim a feature or optimization is complete without verifying it.

**Start with Phase 1 only:** inspect the repository, establish the CMake project, define the core data structures and implement basic order insertion. Then build and test it.

The priority throughout this project is **correctness first, measurable low latency second, and additional features last.**

Add explicit matching semanticsDefine the first-phase acceptance tests
