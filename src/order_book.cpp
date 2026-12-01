#include "flashbook/order_book.hpp"

namespace flashbook {

template <typename BookT>
bool OrderBook::insert_into_book(BookT& book, const Order& order) {
    auto& queue = book[order.price];
    auto it = queue.emplace(queue.end(), order);
    order_index_.emplace(order.id, OrderLocation{order.side, order.price, it});
    return true;
}

template <typename BookT>
void OrderBook::erase_from_book(BookT& book, const OrderLocation& loc) {
    auto level_it = book.find(loc.price);
    if (level_it != book.end()) {
        level_it->second.erase(loc.iterator);
        if (level_it->second.empty()) {
            book.erase(level_it);
        }
    }
}

template <typename BookT>
Quantity OrderBook::level_volume(const BookT& book, Price price) noexcept {
    auto it = book.find(price);
    if (it == book.end()) {
        return 0;
    }
    Quantity total = 0;
    for (const auto& order : it->second) {
        total += order.remaining_quantity;
    }
    return total;
}

bool OrderBook::add_order(const Order& order) {
    if (!order.is_valid() || order.type != OrderType::Limit) {
        return false;
    }
    if (order_index_.contains(order.id)) {
        return false;
    }

    if (order.side == Side::Buy) {
        return insert_into_book(bids_, order);
    }
    return insert_into_book(asks_, order);
}

bool OrderBook::cancel_order(OrderId id) {
    auto it = order_index_.find(id);
    if (it == order_index_.end()) {
        return false;
    }

    const OrderLocation loc = it->second;
    order_index_.erase(it);

    if (loc.side == Side::Buy) {
        erase_from_book(bids_, loc);
    } else {
        erase_from_book(asks_, loc);
    }
    return true;
}

bool OrderBook::has_order(OrderId id) const noexcept {
    return order_index_.contains(id);
}

const Order* OrderBook::get_order(OrderId id) const noexcept {
    auto it = order_index_.find(id);
    if (it == order_index_.end()) {
        return nullptr;
    }
    return &(*it->second.iterator);
}

std::optional<Price> OrderBook::best_bid() const noexcept {
    if (bids_.empty()) {
        return std::nullopt;
    }
    return bids_.begin()->first;
}

std::optional<Price> OrderBook::best_ask() const noexcept {
    if (asks_.empty()) {
        return std::nullopt;
    }
    return asks_.begin()->first;
}

std::size_t OrderBook::bid_level_count() const noexcept {
    return bids_.size();
}

std::size_t OrderBook::ask_level_count() const noexcept {
    return asks_.size();
}

std::size_t OrderBook::order_count() const noexcept {
    return order_index_.size();
}

Quantity OrderBook::volume_at(Side side, Price price) const noexcept {
    if (side == Side::Buy) {
        return level_volume(bids_, price);
    }
    return level_volume(asks_, price);
}

} // namespace flashbook
