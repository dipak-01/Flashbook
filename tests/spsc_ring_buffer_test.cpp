#include "flashbook/concurrent_pipeline.hpp"
#include "flashbook/fast_matching_engine.hpp"
#include "flashbook/spsc_ring_buffer.hpp"
#include "flashbook/workload.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <thread>
#include <vector>

namespace flashbook::test {

TEST(SPSCRingBufferPhase7Test, RespectsCapacityAndWrapAround) {
    SPSCRingBuffer<std::uint64_t, 8> ring;
    EXPECT_TRUE(ring.empty());
    EXPECT_EQ(ring.capacity(), 7U);

    for (std::uint64_t i = 1; i <= 7; ++i) {
        EXPECT_TRUE(ring.try_push(i));
    }
    EXPECT_FALSE(ring.try_push(8)); // Full
    EXPECT_EQ(ring.size(), 7U);

    std::uint64_t val = 0;
    for (std::uint64_t i = 1; i <= 4; ++i) {
        ASSERT_TRUE(ring.try_pop(val));
        EXPECT_EQ(val, i);
    }
    for (std::uint64_t i = 8; i <= 11; ++i) {
        EXPECT_TRUE(ring.try_push(i));
    }
    for (std::uint64_t i = 5; i <= 11; ++i) {
        ASSERT_TRUE(ring.try_pop(val));
        EXPECT_EQ(val, i);
    }
    EXPECT_TRUE(ring.empty());
    EXPECT_FALSE(ring.try_pop(val));
}

TEST(SPSCRingBufferPhase7Test, MultithreadedProducerConsumerPreservesOrder) {
    constexpr std::uint64_t kCount = 100'000;
    SPSCRingBuffer<std::uint64_t, 1024> ring;

    std::thread producer([&]() {
        for (std::uint64_t i = 1; i <= kCount; ++i) {
            while (!ring.try_push(i)) {
                std::this_thread::yield();
            }
        }
    });

    std::uint64_t expected = 1;
    std::thread consumer([&]() {
        std::uint64_t v = 0;
        while (expected <= kCount) {
            if (ring.try_pop(v)) {
                ASSERT_EQ(v, expected);
                ++expected;
            } else {
                std::this_thread::yield();
            }
        }
    });

    producer.join();
    consumer.join();
    EXPECT_EQ(expected, kCount + 1);
    EXPECT_TRUE(ring.empty());
}

TEST(ConcurrentPipelinePhase7Test, MatchesSingleThreadedEngineExactly) {
    const auto events = WorkloadGenerator::generate(
        WorkloadConfig{50'000, 0.50, 0.25, 0.05, 10'000, 50, 1, 100, 2026});

    FastMatchingEngine seq_engine;
    std::vector<Trade> seq_trades;
    seq_trades.reserve(events.size());
    for (const auto& ev : events) {
        if (ev.kind == WorkloadEvent::Kind::Submit) {
            seq_engine.submit_order(ev.order, seq_trades);
        } else {
            seq_engine.cancel_order(ev.cancel_id);
        }
    }

    std::vector<Trade> pipe_trades;
    const auto stats = ConcurrentPipeline::run(events, &pipe_trades);

    EXPECT_EQ(stats.events_processed, events.size());
    EXPECT_EQ(stats.trades_emitted, seq_trades.size());
    EXPECT_EQ(stats.final_resting_orders, seq_engine.order_count());
    ASSERT_EQ(pipe_trades.size(), seq_trades.size());

    for (std::size_t i = 0; i < seq_trades.size(); ++i) {
        EXPECT_EQ(pipe_trades[i].id, seq_trades[i].id);
        EXPECT_EQ(pipe_trades[i].buy_order_id, seq_trades[i].buy_order_id);
        EXPECT_EQ(pipe_trades[i].sell_order_id, seq_trades[i].sell_order_id);
        EXPECT_EQ(pipe_trades[i].price, seq_trades[i].price);
        EXPECT_EQ(pipe_trades[i].quantity, seq_trades[i].quantity);
    }
}

} // namespace flashbook::test
