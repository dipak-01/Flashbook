#pragma once

#include "flashbook/order.hpp"
#include "flashbook/types.hpp"

#include <cstddef>
#include <functional>
#include <list>
#include <map>
#include <optional>
#include <unordered_map>

namespace flashbook {

class OrderBook {
public:
    using OrderQueue = std::list<Order>;
    using BidBook = std::map<Price, OrderQueue, std::greater<Price>>;
    using AskBook = std::map<Price, OrderQueue, std::less<Price>>;

    // Inserts a resting limit order into the book.
    // Returns false if the order is invalid, not a limit order, or has a duplicate ID.
    bool add_order(const Order& order);

    // Cancels and removes a resting order by ID in O(1) average time.
    // Returns false if the order ID is not found.
    bool cancel_order(OrderId id);

    [[nodiscard]] bool has_order(OrderId id) const noexcept;
    [[nodiscard]] const Order* get_order(OrderId id) const noexcept;

    [[nodiscard]] std::optional<Price> best_bid() const noexcept;
    [[nodiscard]] std::optional<Price> best_ask() const noexcept;

    [[nodiscard]] std::size_t bid_level_count() const noexcept;
    [[nodiscard]] std::size_t ask_level_count() const noexcept;
    [[nodiscard]] std::size_t order_count() const noexcept;

    [[nodiscard]] Quantity volume_at(Side side, Price price) const noexcept;

    [[nodiscard]] const BidBook& bids() const noexcept { return bids_; }
    [[nodiscard]] const AskBook& asks() const noexcept { return asks_; }

protected:
    friend class MatchingEngine;

    struct OrderLocation {
        Side side;
        Price price;
        OrderQueue::iterator iterator;
    };

    template <typename BookT>
    bool insert_into_book(BookT& book, const Order& order);

    template <typename BookT>
    void erase_from_book(BookT& book, const OrderLocation& loc);

    template <typename BookT>
    [[nodiscard]] static Quantity level_volume(const BookT& book, Price price) noexcept;

    BidBook bids_;
    AskBook asks_;
    std::unordered_map<OrderId, OrderLocation> order_index_;
};

} // namespace flashbook
