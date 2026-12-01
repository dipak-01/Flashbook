#include "flashbook/matching_engine.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

namespace flashbook::test {

TEST(EdgeCasesPhase4Test, SellMarketOrderSweepsDescendingBidLevels) {
    MatchingEngine engine;
    engine.submit_order({1, Side::Buy, OrderType::Limit, 10000, 10, 1});
    engine.submit_order({2, Side::Buy, OrderType::Limit, 10030, 5, 2});
    engine.submit_order({3, Side::Buy, OrderType::Limit, 10030, 8, 3});
    engine.submit_order({4, Side::Buy, OrderType::Limit, 10010, 7, 4});

    auto res = engine.submit_order({5, Side::Sell, OrderType::Market, 0, 22, 5});
    EXPECT_EQ(res.status, OrderStatus::Filled);
    EXPECT_EQ(res.filled_quantity, 22U);
    ASSERT_EQ(res.trades.size(), 4U);

    EXPECT_EQ(res.trades[0].buy_order_id, 2U);
    EXPECT_EQ(res.trades[0].price, 10030);
    EXPECT_EQ(res.trades[0].quantity, 5U);

    EXPECT_EQ(res.trades[1].buy_order_id, 3U);
    EXPECT_EQ(res.trades[1].price, 10030);
    EXPECT_EQ(res.trades[1].quantity, 8U);

    EXPECT_EQ(res.trades[2].buy_order_id, 4U);
    EXPECT_EQ(res.trades[2].price, 10010);
    EXPECT_EQ(res.trades[2].quantity, 7U);

    EXPECT_EQ(res.trades[3].buy_order_id, 1U);
    EXPECT_EQ(res.trades[3].price, 10000);
    EXPECT_EQ(res.trades[3].quantity, 2U);

    EXPECT_EQ(engine.book().best_bid(), 10000);
    EXPECT_EQ(engine.book().volume_at(Side::Buy, 10000), 8U);
}

TEST(EdgeCasesPhase4Test, CancelMiddleOrderPreservesFifoPriority) {
    MatchingEngine engine;
    engine.submit_order({1, Side::Sell, OrderType::Limit, 10050, 10, 1});
    engine.submit_order({2, Side::Sell, OrderType::Limit, 10050, 10, 2});
    engine.submit_order({3, Side::Sell, OrderType::Limit, 10050, 10, 3});

    ASSERT_TRUE(engine.cancel_order(2));
    EXPECT_EQ(engine.book().volume_at(Side::Sell, 10050), 20U);

    auto res = engine.submit_order({4, Side::Buy, OrderType::Limit, 10050, 15, 4});
    ASSERT_EQ(res.trades.size(), 2U);
    EXPECT_EQ(res.trades[0].sell_order_id, 1U);
    EXPECT_EQ(res.trades[0].quantity, 10U);
    EXPECT_EQ(res.trades[1].sell_order_id, 3U);
    EXPECT_EQ(res.trades[1].quantity, 5U);
}

TEST(EdgeCasesPhase4Test, RejectsInvalidAndDuplicateOrdersInEngine) {
    MatchingEngine engine;
    EXPECT_EQ(engine.submit_order({0, Side::Buy, OrderType::Limit, 100, 10}).status,
              OrderStatus::Rejected);
    EXPECT_EQ(engine.submit_order({1, Side::Buy, OrderType::Limit, 100, 0}).status,
              OrderStatus::Rejected);
    EXPECT_EQ(engine.submit_order({2, Side::Buy, OrderType::Limit, 0, 10}).status,
              OrderStatus::Rejected);
    EXPECT_EQ(engine.submit_order({3, Side::Sell, OrderType::Limit, -10, 10}).status,
              OrderStatus::Rejected);

    EXPECT_EQ(engine.submit_order({10, Side::Buy, OrderType::Limit, 100, 10}).status,
              OrderStatus::New);
    EXPECT_EQ(engine.submit_order({10, Side::Sell, OrderType::Limit, 105, 10}).status,
              OrderStatus::Rejected);
}

TEST(EdgeCasesPhase4Test, DeterministicExecutionAndVolumeConservation) {
    auto run_sequence = []() {
        MatchingEngine engine;
        std::vector<Trade> all_trades;
        Quantity total_limit_submitted = 0;
        Quantity total_cancelled = 0;

        for (std::uint64_t i = 1; i <= 200; ++i) {
            const Side side = (i % 2 == 0) ? Side::Buy : Side::Sell;
            const Price price = 10000 + static_cast<Price>((i * 7) % 25);
            const Quantity qty = 5 + (i % 13);
            total_limit_submitted += qty;

            auto res = engine.submit_order(
                {i, side, OrderType::Limit, price, qty, i});
            all_trades.insert(all_trades.end(), res.trades.begin(), res.trades.end());

            if (i % 5 == 0 && i > 10) {
                const OrderId cancel_id = i - 3;
                if (const Order* resting = engine.book().get_order(cancel_id)) {
                    const Quantity rem = resting->remaining_quantity;
                    if (engine.cancel_order(cancel_id)) {
                        total_cancelled += rem;
                    }
                }
            }
        }

        Quantity traded_qty = 0;
        for (const auto& t : all_trades) {
            traded_qty += t.quantity;
        }

        Quantity resting_qty = 0;
        for (const auto& [price, q] : engine.book().bids()) {
            for (const auto& o : q) {
                resting_qty += o.remaining_quantity;
            }
        }
        for (const auto& [price, q] : engine.book().asks()) {
            for (const auto& o : q) {
                resting_qty += o.remaining_quantity;
            }
        }

        EXPECT_EQ(total_limit_submitted,
                  resting_qty + 2 * traded_qty + total_cancelled);
        return all_trades;
    };

    const auto trades_a = run_sequence();
    const auto trades_b = run_sequence();
    ASSERT_EQ(trades_a.size(), trades_b.size());
    for (std::size_t i = 0; i < trades_a.size(); ++i) {
        EXPECT_EQ(trades_a[i].id, trades_b[i].id);
        EXPECT_EQ(trades_a[i].buy_order_id, trades_b[i].buy_order_id);
        EXPECT_EQ(trades_a[i].sell_order_id, trades_b[i].sell_order_id);
        EXPECT_EQ(trades_a[i].price, trades_b[i].price);
        EXPECT_EQ(trades_a[i].quantity, trades_b[i].quantity);
    }
}

} // namespace flashbook::test
