#include "flashbook/fast_matching_engine.hpp"
#include "flashbook/matching_engine.hpp"
#include "flashbook/workload.hpp"

#include <gtest/gtest.h>

#include <vector>

namespace flashbook::test {

TEST(FastEnginePhase6Test, MatchesBaselineEngineIdenticallyOnSyntheticWorkload) {
    const auto events = WorkloadGenerator::generate(
        WorkloadConfig{20'000, 0.50, 0.25, 0.08, 10'000, 40, 1, 100, 1337});

    MatchingEngine baseline;
    FastMatchingEngine fast(1 << 15);
    std::vector<Trade> fast_trades;

    for (const auto& ev : events) {
        if (ev.kind == WorkloadEvent::Kind::Submit) {
            const auto base_res = baseline.submit_order(ev.order);
            fast_trades.clear();
            const auto fast_res = fast.submit_order(ev.order, fast_trades);

            ASSERT_EQ(fast_res.status, base_res.status);
            ASSERT_EQ(fast_res.filled_quantity, base_res.filled_quantity);
            ASSERT_EQ(fast_res.remaining_quantity, base_res.remaining_quantity);
            ASSERT_EQ(fast_trades.size(), base_res.trades.size());

            for (std::size_t i = 0; i < base_res.trades.size(); ++i) {
                EXPECT_EQ(fast_trades[i].id, base_res.trades[i].id);
                EXPECT_EQ(fast_trades[i].buy_order_id, base_res.trades[i].buy_order_id);
                EXPECT_EQ(fast_trades[i].sell_order_id, base_res.trades[i].sell_order_id);
                EXPECT_EQ(fast_trades[i].price, base_res.trades[i].price);
                EXPECT_EQ(fast_trades[i].quantity, base_res.trades[i].quantity);
            }
        } else {
            EXPECT_EQ(fast.cancel_order(ev.cancel_id),
                      baseline.cancel_order(ev.cancel_id));
        }

        ASSERT_EQ(fast.order_count(), baseline.book().order_count());
        ASSERT_EQ(fast.best_bid(), baseline.book().best_bid());
        ASSERT_EQ(fast.best_ask(), baseline.book().best_ask());
    }

    EXPECT_EQ(fast.trade_count(), baseline.trade_count());
}

} // namespace flashbook::test
