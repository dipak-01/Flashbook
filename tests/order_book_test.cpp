#include "flashbook/order_book.hpp"

#include <gtest/gtest.h>

namespace flashbook::test {

TEST(OrderBookPhase1Test, EmptyBookHasNoBestBidOrAsk) {
    OrderBook book;
    EXPECT_EQ(book.order_count(), 0U);
    EXPECT_EQ(book.bid_level_count(), 0U);
    EXPECT_EQ(book.ask_level_count(), 0U);
    EXPECT_FALSE(book.best_bid().has_value());
    EXPECT_FALSE(book.best_ask().has_value());
}

TEST(OrderBookPhase1Test, InsertsValidBuyAndSellLimitOrders) {
    OrderBook book;
    EXPECT_TRUE(book.add_order({1, Side::Buy, OrderType::Limit, 10000, 10, 1}));
    EXPECT_TRUE(book.add_order({2, Side::Buy, OrderType::Limit, 10050, 25, 2}));
    EXPECT_TRUE(book.add_order({3, Side::Sell, OrderType::Limit, 10100, 15, 3}));
    EXPECT_TRUE(book.add_order({4, Side::Sell, OrderType::Limit, 10080, 5, 4}));

    EXPECT_EQ(book.order_count(), 4U);
    EXPECT_EQ(book.bid_level_count(), 2U);
    EXPECT_EQ(book.ask_level_count(), 2U);
    EXPECT_EQ(book.best_bid(), 10050);
    EXPECT_EQ(book.best_ask(), 10080);

    EXPECT_TRUE(book.has_order(1));
    EXPECT_FALSE(book.has_order(999));

    const Order* order2 = book.get_order(2);
    ASSERT_NE(order2, nullptr);
    EXPECT_EQ(order2->price, 10050);
    EXPECT_EQ(order2->remaining_quantity, 25U);
}

TEST(OrderBookPhase1Test, RejectsDuplicateAndInvalidOrders) {
    OrderBook book;
    EXPECT_FALSE(book.add_order({0, Side::Buy, OrderType::Limit, 10000, 10}));
    EXPECT_FALSE(book.add_order({1, Side::Buy, OrderType::Limit, 10000, 0}));
    EXPECT_FALSE(book.add_order({2, Side::Buy, OrderType::Limit, 0, 10}));
    EXPECT_FALSE(book.add_order({3, Side::Buy, OrderType::Limit, -5, 10}));
    EXPECT_FALSE(book.add_order({4, Side::Buy, OrderType::Market, 0, 10}));

    EXPECT_TRUE(book.add_order({10, Side::Buy, OrderType::Limit, 10000, 10}));
    EXPECT_FALSE(book.add_order({10, Side::Sell, OrderType::Limit, 10100, 5}));
    EXPECT_EQ(book.order_count(), 1U);
}

TEST(OrderBookPhase1Test, PreservesFifoOrderingAndAggregatesVolumeAtPriceLevel) {
    OrderBook book;
    ASSERT_TRUE(book.add_order({1, Side::Buy, OrderType::Limit, 10000, 10, 1}));
    ASSERT_TRUE(book.add_order({2, Side::Buy, OrderType::Limit, 10000, 20, 2}));
    ASSERT_TRUE(book.add_order({3, Side::Buy, OrderType::Limit, 10000, 30, 3}));

    EXPECT_EQ(book.bid_level_count(), 1U);
    EXPECT_EQ(book.volume_at(Side::Buy, 10000), 60U);
    EXPECT_EQ(book.volume_at(Side::Buy, 9999), 0U);

    const auto& queue = book.bids().at(10000);
    ASSERT_EQ(queue.size(), 3U);
    auto it = queue.begin();
    EXPECT_EQ(it->id, 1U);
    ++it;
    EXPECT_EQ(it->id, 2U);
    ++it;
    EXPECT_EQ(it->id, 3U);
}

} // namespace flashbook::test
