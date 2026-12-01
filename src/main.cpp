#include "flashbook/order_book.hpp"

#include <iostream>

int main() {
    flashbook::OrderBook book;
    book.add_order({1, flashbook::Side::Buy, flashbook::OrderType::Limit, 10050, 10, 1});
    book.add_order({2, flashbook::Side::Sell, flashbook::OrderType::Limit, 10060, 5, 2});

    std::cout << "FlashBook initialized. Orders: " << book.order_count()
              << ", Best Bid: " << book.best_bid().value_or(0)
              << ", Best Ask: " << book.best_ask().value_or(0) << '\n';
    return 0;
}
