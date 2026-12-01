#include "flashbook/fast_matching_engine.hpp"

#include <algorithm>
#include <bit>

namespace flashbook {

FastMatchingEngine::FlatOrderIndex::FlatOrderIndex(std::size_t initial_pow2) {
    const std::size_t cap = std::bit_ceil(std::max<std::size_t>(initial_pow2, 16));
    table_.resize(cap);
    mask_ = cap - 1;
}

std::size_t FastMatchingEngine::FlatOrderIndex::hash_id(OrderId id) noexcept {
    // SplitMix64 finalizer for uniform distribution of sequential OrderIds.
    id ^= id >> 30;
    id *= 0xbf58476d1ce4e5b9ULL;
    id ^= id >> 27;
    id *= 0x94d049bb133111ebULL;
    id ^= id >> 31;
    return static_cast<std::size_t>(id);
}

std::uint32_t FastMatchingEngine::FlatOrderIndex::find(OrderId id) const noexcept {
    std::size_t idx = hash_id(id) & mask_;
    while (true) {
        const Entry& e = table_[idx];
        if (e.key == id) {
            return e.value;
        }
        if (e.key == 0) {
            return kNullIdx;
        }
        idx = (idx + 1) & mask_;
    }
}

void FastMatchingEngine::FlatOrderIndex::rehash(std::size_t new_cap) {
    std::vector<Entry> old = std::move(table_);
    table_.assign(new_cap, Entry{});
    mask_ = new_cap - 1;
    size_ = 0;
    tombstones_ = 0;

    for (const auto& e : old) {
        if (e.key != 0 && e.key != kTombstone) {
            insert(e.key, e.value);
        }
    }
}

void FastMatchingEngine::FlatOrderIndex::insert(OrderId id, std::uint32_t slot) {
    if ((size_ + tombstones_ + 1) * 10 >= table_.size() * 7) {
        const std::size_t next_cap =
            (size_ * 2 >= table_.size()) ? table_.size() * 2 : table_.size();
        rehash(next_cap);
    }

    std::size_t idx = hash_id(id) & mask_;
    std::size_t first_tombstone = table_.size();
    while (true) {
        Entry& e = table_[idx];
        if (e.key == 0) {
            const std::size_t target =
                (first_tombstone < table_.size()) ? first_tombstone : idx;
            if (target != idx) {
                --tombstones_;
            }
            table_[target] = Entry{id, slot};
            ++size_;
            return;
        }
        if (e.key == kTombstone && first_tombstone == table_.size()) {
            first_tombstone = idx;
        } else if (e.key == id) {
            e.value = slot;
            return;
        }
        idx = (idx + 1) & mask_;
    }
}

bool FastMatchingEngine::FlatOrderIndex::erase(OrderId id) noexcept {
    std::size_t idx = hash_id(id) & mask_;
    while (true) {
        Entry& e = table_[idx];
        if (e.key == id) {
            e.key = kTombstone;
            e.value = kNullIdx;
            --size_;
            ++tombstones_;
            return true;
        }
        if (e.key == 0) {
            return false;
        }
        idx = (idx + 1) & mask_;
    }
}

FastMatchingEngine::FastMatchingEngine(std::size_t initial_capacity)
    : order_index_(initial_capacity * 2) {
    pool_.reserve(initial_capacity);
}

std::uint32_t FastMatchingEngine::alloc_node(const Order& order) {
    std::uint32_t idx;
    if (free_head_ != kNullIdx) {
        idx = free_head_;
        free_head_ = pool_[idx].next;
        pool_[idx] = OrderNode{order, kNullIdx, kNullIdx};
    } else {
        idx = static_cast<std::uint32_t>(pool_.size());
        pool_.push_back(OrderNode{order, kNullIdx, kNullIdx});
    }
    ++active_orders_;
    return idx;
}

void FastMatchingEngine::free_node(std::uint32_t idx) noexcept {
    pool_[idx].next = free_head_;
    pool_[idx].prev = kNullIdx;
    free_head_ = idx;
    --active_orders_;
}

template <typename BookT>
void FastMatchingEngine::insert_resting(BookT& book, const Order& order) {
    const std::uint32_t idx = alloc_node(order);
    PriceLevel& level = book[order.price];
    if (level.tail == kNullIdx) {
        level.head = idx;
        level.tail = idx;
    } else {
        pool_[level.tail].next = idx;
        pool_[idx].prev = level.tail;
        level.tail = idx;
    }
    level.total_volume += order.remaining_quantity;
    order_index_.insert(order.id, idx);
}

template <typename BookT>
void FastMatchingEngine::unlink_node(BookT& book, Price price, std::uint32_t idx) {
    auto level_it = book.find(price);
    if (level_it == book.end()) {
        return;
    }
    PriceLevel& level = level_it->second;
    const OrderNode& node = pool_[idx];

    if (node.prev != kNullIdx) {
        pool_[node.prev].next = node.next;
    } else {
        level.head = node.next;
    }

    if (node.next != kNullIdx) {
        pool_[node.next].prev = node.prev;
    } else {
        level.tail = node.prev;
    }

    level.total_volume -= node.order.remaining_quantity;
    if (level.head == kNullIdx) {
        book.erase(level_it);
    }
    free_node(idx);
}

template <typename OppositeBookT, typename PriceCrossedPred>
void FastMatchingEngine::match_against(Order& incoming,
                                       OppositeBookT& opposite_book,
                                       PriceCrossedPred is_crossed,
                                       std::vector<Trade>& out_trades) {
    while (incoming.remaining_quantity > 0 && !opposite_book.empty()) {
        auto level_it = opposite_book.begin();
        const Price level_price = level_it->first;
        if (!is_crossed(level_price)) {
            break;
        }

        PriceLevel& level = level_it->second;
        while (incoming.remaining_quantity > 0 && level.head != kNullIdx) {
            const std::uint32_t resting_idx = level.head;
            Order& resting = pool_[resting_idx].order;
            const Quantity fill_qty =
                std::min(incoming.remaining_quantity, resting.remaining_quantity);

            incoming.remaining_quantity -= fill_qty;
            resting.remaining_quantity -= fill_qty;
            level.total_volume -= fill_qty;

            const OrderId buy_id =
                (incoming.side == Side::Buy) ? incoming.id : resting.id;
            const OrderId sell_id =
                (incoming.side == Side::Sell) ? incoming.id : resting.id;

            out_trades.push_back(Trade{
                next_trade_id_++,
                buy_id,
                sell_id,
                level_price,
                fill_qty,
                incoming.timestamp
            });

            if (resting.remaining_quantity == 0) {
                order_index_.erase(resting.id);
                const std::uint32_t next_idx = pool_[resting_idx].next;
                level.head = next_idx;
                if (next_idx != kNullIdx) {
                    pool_[next_idx].prev = kNullIdx;
                } else {
                    level.tail = kNullIdx;
                }
                free_node(resting_idx);
            } else {
                resting.status = OrderStatus::PartiallyFilled;
            }
        }

        if (level.head == kNullIdx) {
            opposite_book.erase(level_it);
        }
    }
}

FastMatchingEngine::SubmitSummary FastMatchingEngine::submit_order(
    Order order,
    std::vector<Trade>& out_trades) {
    SubmitSummary summary;
    if (!order.is_valid() || order_index_.find(order.id) != kNullIdx) {
        summary.status = OrderStatus::Rejected;
        summary.remaining_quantity = order.quantity;
        return summary;
    }

    order.remaining_quantity = order.quantity;
    order.status = OrderStatus::New;

    if (order.type == OrderType::Market) {
        auto always_cross = [](Price) { return true; };
        if (order.side == Side::Buy) {
            match_against(order, asks_, always_cross, out_trades);
        } else {
            match_against(order, bids_, always_cross, out_trades);
        }
    } else if (order.side == Side::Buy) {
        const Price limit_price = order.price;
        match_against(
            order,
            asks_,
            [limit_price](Price ask_price) { return ask_price <= limit_price; },
            out_trades);
    } else {
        const Price limit_price = order.price;
        match_against(
            order,
            bids_,
            [limit_price](Price bid_price) { return bid_price >= limit_price; },
            out_trades);
    }

    summary.filled_quantity = order.filled_quantity();
    summary.remaining_quantity = order.remaining_quantity;

    if (order.remaining_quantity == 0) {
        summary.status = OrderStatus::Filled;
    } else if (order.type == OrderType::Market) {
        summary.status = (summary.filled_quantity > 0)
                             ? OrderStatus::PartiallyFilled
                             : OrderStatus::Cancelled;
    } else {
        order.status = (summary.filled_quantity > 0)
                           ? OrderStatus::PartiallyFilled
                           : OrderStatus::New;
        summary.status = order.status;
        if (order.side == Side::Buy) {
            insert_resting(bids_, order);
        } else {
            insert_resting(asks_, order);
        }
    }

    return summary;
}

FastMatchingEngine::SubmitSummary FastMatchingEngine::submit_order(Order order) {
    scratch_trades_.clear();
    return submit_order(order, scratch_trades_);
}

bool FastMatchingEngine::cancel_order(OrderId id) {
    const std::uint32_t idx = order_index_.find(id);
    if (idx == kNullIdx) {
        return false;
    }
    const Order& ord = pool_[idx].order;
    const Side side = ord.side;
    const Price price = ord.price;
    order_index_.erase(id);

    if (side == Side::Buy) {
        unlink_node(bids_, price, idx);
    } else {
        unlink_node(asks_, price, idx);
    }
    return true;
}

bool FastMatchingEngine::has_order(OrderId id) const noexcept {
    return order_index_.find(id) != kNullIdx;
}

std::optional<Price> FastMatchingEngine::best_bid() const noexcept {
    if (bids_.empty()) {
        return std::nullopt;
    }
    return bids_.begin()->first;
}

std::optional<Price> FastMatchingEngine::best_ask() const noexcept {
    if (asks_.empty()) {
        return std::nullopt;
    }
    return asks_.begin()->first;
}

Quantity FastMatchingEngine::volume_at(Side side, Price price) const noexcept {
    if (side == Side::Buy) {
        auto it = bids_.find(price);
        return (it != bids_.end()) ? it->second.total_volume : 0;
    }
    auto it = asks_.find(price);
    return (it != asks_.end()) ? it->second.total_volume : 0;
}

} // namespace flashbook
