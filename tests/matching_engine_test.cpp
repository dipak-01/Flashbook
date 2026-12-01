#include "flashbook/matching_engine.hpp"

#include <gtest/gtest.h>

namespace flashbook::test {

TEST(MatchingEnginePhase2Test, NonCrossingLimitOrdersRestInBook) {
    MatchingEngine engine;

    auto res1 = engine.submit_order({1, Side::Buy, OrderType::Limit, 10000, 10, 1});
    EXPECT_EQ(res1.status, OrderStatus::New);
    EXPECT_EQ(res1.filled_quantity, 0U);
    EXPECT_EQ(res1.remaining_quantity, 10U);
    EXPECT_TRUE(res1.trades.empty());

    auto res2 = engine.submit_order({2, Side::Sell, OrderType::Limit, 10050, 15, 2});
    EXPECT_EQ(res2.status, OrderStatus::New);
    EXPECT_TRUE(res2.trades.empty());

    EXPECT_EQ(engine.book().best_bid(), 10000);
    EXPECT_EQ(engine.book().best_ask(), 10050);
    EXPECT_EQ(engine.book().order_count(), 2U);
}

TEST(MatchingEnginePhase2Test, ExactMatchClearsBothOrdersAtRestingPrice) {
    MatchingEngine engine;
    engine.submit_order({1, Side::Sell, OrderType::Limit, 10050, 10, 1});

    // Aggressive buy at higher limit price executes at resting ask (10050).
    auto res = engine.submit_order({2, Side::Buy, OrderType::Limit, 10080, 10, 2});
    EXPECT_EQ(res.status, OrderStatus::Filled);
    EXPECT_EQ(res.filled_quantity, 10U);
    EXPECT_EQ(res.remaining_quantity, 0U);
    ASSERT_EQ(res.trades.size(), 1U);

    EXPECT_EQ(res.trades[0].id, 1U);
    EXPECT_EQ(res.trades[0].buy_order_id, 2U);
    EXPECT_EQ(res.trades[0].sell_order_id, 1U);
    EXPECT_EQ(res.trades[0].price, 10050);
    EXPECT_EQ(res.trades[0].quantity, 10U);

    EXPECT_EQ(engine.book().order_count(), 0U);
    EXPECT_FALSE(engine.book().best_ask().has_value());
}

TEST(MatchingEnginePhase2Test, PartialFillLeavesRemainingOnBook) {
    MatchingEngine engine;
    engine.submit_order({1, Side::Buy, OrderType::Limit, 10000, 25, 1});

    auto res1 = engine.submit_order({2, Side::Sell, OrderType::Limit, 9990, 10, 2});
    EXPECT_EQ(res1.status, OrderStatus::Filled);
    EXPECT_EQ(res1.filled_quantity, 10U);
    ASSERT_EQ(res1.trades.size(), 1U);
    EXPECT_EQ(res1.trades[0].price, 10000);

    const Order* resting = engine.book().get_order(1);
    ASSERT_NE(resting, nullptr);
    EXPECT_EQ(resting->remaining_quantity, 15U);
    EXPECT_EQ(resting->status, OrderStatus::PartiallyFilled);

    // Incoming sell larger than resting buy: partially fills, remainder rests as ask.
    auto res2 = engine.submit_order({3, Side::Sell, OrderType::Limit, 10000, 20, 3});
    EXPECT_EQ(res2.status, OrderStatus::PartiallyFilled);
    EXPECT_EQ(res2.filled_quantity, 15U);
    EXPECT_EQ(res2.remaining_quantity, 5U);
    ASSERT_EQ(res2.trades.size(), 1U);
    EXPECT_EQ(res2.trades[0].quantity, 15U);

    EXPECT_FALSE(engine.book().has_order(1));
    EXPECT_TRUE(engine.book().has_order(3));
    EXPECT_EQ(engine.book().best_ask(), 10000);
    EXPECT_EQ(engine.book().volume_at(Side::Sell, 10000), 5U);
}

TEST(MatchingEnginePhase2Test, EnforcesPriceTimePriorityAcrossLevels) {
    MatchingEngine engine;
    // Two asks at 10050 (FIFO: 1 then 2), one ask at 10060 (id 3).
    engine.submit_order({1, Side::Sell, OrderType::Limit, 10050, 5, 1});
    engine.submit_order({2, Side::Sell, OrderType::Limit, 10050, 7, 2});
    engine.submit_order({3, Side::Sell, OrderType::Limit, 10060, 10, 3});

    auto res = engine.submit_order({4, Side::Buy, OrderType::Limit, 10060, 15, 4});
    EXPECT_EQ(res.status, OrderStatus::Filled);
    EXPECT_EQ(res.filled_quantity, 15U);
    ASSERT_EQ(res.trades.size(), 3U);

    EXPECT_EQ(res.trades[0].sell_order_id, 1U);
    EXPECT_EQ(res.trades[0].price, 10050);
    EXPECT_EQ(res.trades[0].quantity, 5U);

    EXPECT_EQ(res.trades[1].sell_order_id, 2U);
    EXPECT_EQ(res.trades[1].price, 10050);
    EXPECT_EQ(res.trades[1].quantity, 7U);

    EXPECT_EQ(res.trades[2].sell_order_id, 3U);
    EXPECT_EQ(res.trades[2].price, 10060);
    EXPECT_EQ(res.trades[2].quantity, 3U);

    EXPECT_EQ(engine.book().best_ask(), 10060);
    EXPECT_EQ(engine.book().volume_at(Side::Sell, 10060), 7U);
}

TEST(MatchingEnginePhase3Test, CancelsRestingOrderAndRemovesEmptyPriceLevel) {
    MatchingEngine engine;
    engine.submit_order({1, Side::Buy, OrderType::Limit, 10000, 10, 1});
    engine.submit_order({2, Side::Buy, OrderType::Limit, 10010, 20, 2});

    EXPECT_TRUE(engine.cancel_order(2));
    EXPECT_FALSE(engine.cancel_order(2));
    EXPECT_FALSE(engine.book().has_order(2));
    EXPECT_EQ(engine.book().best_bid(), 10000);
    EXPECT_EQ(engine.book().bid_level_count(), 1U);

    EXPECT_TRUE(engine.cancel_order(1));
    EXPECT_EQ(engine.book().order_count(), 0U);
    EXPECT_FALSE(engine.book().best_bid().has_value());
}

TEST(MatchingEnginePhase3Test, MarketOrderSweepsBookAndDoesNotRest) {
    MatchingEngine engine;
    engine.submit_order({1, Side::Sell, OrderType::Limit, 10050, 10, 1});
    engine.submit_order({2, Side::Sell, OrderType::Limit, 10070, 15, 2});

    auto res = engine.submit_order({3, Side::Buy, OrderType::Market, 0, 30, 3});
    EXPECT_EQ(res.status, OrderStatus::PartiallyFilled);
    EXPECT_EQ(res.filled_quantity, 25U);
    EXPECT_EQ(res.remaining_quantity, 5U);
    ASSERT_EQ(res.trades.size(), 2U);
    EXPECT_EQ(res.trades[0].price, 10050);
    EXPECT_EQ(res.trades[1].price, 10070);

    // Unfilled market remainder must not rest on the bid book.
    EXPECT_EQ(engine.book().order_count(), 0U);
    EXPECT_FALSE(engine.book().has_order(3));

    // Market order on empty book is cancelled with 0 fills.
    auto empty_mkt = engine.submit_order({4, Side::Sell, OrderType::Market, 0, 10, 4});
    EXPECT_EQ(empty_mkt.status, OrderStatus::Cancelled);
    EXPECT_EQ(empty_mkt.filled_quantity, 0U);
    EXPECT_TRUE(empty_mkt.trades.empty());
}

} // namespace flashbook::test
