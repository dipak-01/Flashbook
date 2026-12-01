#pragma once

#include "flashbook/fast_matching_engine.hpp"
#include "flashbook/spsc_ring_buffer.hpp"
#include "flashbook/trade.hpp"
#include "flashbook/workload.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <thread>
#include <vector>

namespace flashbook {

struct PipelineStats {
    std::size_t events_processed{0};
    std::size_t trades_emitted{0};
    std::size_t final_resting_orders{0};
};

// Runs a 3-stage lock-free SPSC pipeline:
//   Producer thread -> [Command Ring] -> Matching Engine thread -> [Trade Ring] -> Consumer thread
class ConcurrentPipeline {
public:
    static constexpr std::size_t kRingCapacity = 1 << 14; // 16384 slots

    static PipelineStats run(const std::vector<WorkloadEvent>& events,
                             std::vector<Trade>* captured_trades = nullptr) {
        SPSCRingBuffer<WorkloadEvent, kRingCapacity> cmd_ring;
        SPSCRingBuffer<Trade, kRingCapacity> trade_ring;

        std::atomic<bool> producer_done{false};
        std::atomic<bool> engine_done{false};

        PipelineStats stats;
        std::vector<Trade> local_trades;
        local_trades.reserve(events.size());

        std::thread consumer([&]() {
            Trade t{};
            while (!engine_done.load(std::memory_order_acquire) ||
                   !trade_ring.empty()) {
                if (trade_ring.try_pop(t)) {
                    ++stats.trades_emitted;
                    if (captured_trades != nullptr) {
                        local_trades.push_back(t);
                    }
                } else {
                    std::this_thread::yield();
                }
            }
        });

        std::thread engine_thread([&]() {
            FastMatchingEngine engine;
            std::vector<Trade> batch_trades;
            batch_trades.reserve(64);

            WorkloadEvent ev{};
            while (!producer_done.load(std::memory_order_acquire) ||
                   !cmd_ring.empty()) {
                if (cmd_ring.try_pop(ev)) {
                    ++stats.events_processed;
                    if (ev.kind == WorkloadEvent::Kind::Submit) {
                        batch_trades.clear();
                        engine.submit_order(ev.order, batch_trades);
                        for (const auto& t : batch_trades) {
                            while (!trade_ring.try_push(t)) {
                                std::this_thread::yield();
                            }
                        }
                    } else {
                        engine.cancel_order(ev.cancel_id);
                    }
                } else {
                    std::this_thread::yield();
                }
            }
            stats.final_resting_orders = engine.order_count();
            engine_done.store(true, std::memory_order_release);
        });

        std::thread producer([&]() {
            for (const auto& ev : events) {
                while (!cmd_ring.try_push(ev)) {
                    std::this_thread::yield();
                }
            }
            producer_done.store(true, std::memory_order_release);
        });

        producer.join();
        engine_thread.join();
        consumer.join();

        if (captured_trades != nullptr) {
            *captured_trades = std::move(local_trades);
        }
        return stats;
    }
};

} // namespace flashbook
