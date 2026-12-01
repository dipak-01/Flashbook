#pragma once

#include "flashbook/order.hpp"
#include "flashbook/trade.hpp"
#include "flashbook/types.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <vector>

namespace flashbook {

// Low-latency matching engine using:
// - Contiguous slab-allocated OrderNode pool with O(1) free list (no per-order heap allocs)
// - Intrusive doubly-linked FIFO queue per price level with cached total_volume
// - Open-addressing flat hash map for O(1) OrderId -> pool slot lookup
class FastMatchingEngine {
public:
    static constexpr std::uint32_t kNullIdx = std::numeric_limits<std::uint32_t>::max();

    struct SubmitSummary {
        OrderStatus status{OrderStatus::Rejected};
        Quantity filled_quantity{0};
        Quantity remaining_quantity{0};
    };

    explicit FastMatchingEngine(std::size_t initial_capacity = 1 << 16);

    // Zero-allocation hot-path submission: appends trades into caller-owned buffer.
    SubmitSummary submit_order(Order order, std::vector<Trade>& out_trades);

    // Convenience overload when caller doesn't pass a reusable trade buffer.
    SubmitSummary submit_order(Order order);

    bool cancel_order(OrderId id);

    [[nodiscard]] bool has_order(OrderId id) const noexcept;
    [[nodiscard]] std::optional<Price> best_bid() const noexcept;
    [[nodiscard]] std::optional<Price> best_ask() const noexcept;
    [[nodiscard]] std::size_t order_count() const noexcept { return active_orders_; }
    [[nodiscard]] TradeId trade_count() const noexcept { return next_trade_id_ - 1; }
    [[nodiscard]] Quantity volume_at(Side side, Price price) const noexcept;

private:
    struct OrderNode {
        Order order{};
        std::uint32_t prev{kNullIdx};
        std::uint32_t next{kNullIdx};
    };

    struct PriceLevel {
        std::uint32_t head{kNullIdx};
        std::uint32_t tail{kNullIdx};
        Quantity total_volume{0};
    };

    using BidBook = std::map<Price, PriceLevel, std::greater<Price>>;
    using AskBook = std::map<Price, PriceLevel, std::less<Price>>;

    // Open-addressing hash table mapping OrderId -> pool index.
    class FlatOrderIndex {
    public:
        explicit FlatOrderIndex(std::size_t initial_pow2 = 1 << 17);

        [[nodiscard]] std::uint32_t find(OrderId id) const noexcept;
        void insert(OrderId id, std::uint32_t slot);
        bool erase(OrderId id) noexcept;

    private:
        struct Entry {
            OrderId key{0}; // 0 = empty, kTombstone = deleted
            std::uint32_t value{kNullIdx};
        };

        static constexpr OrderId kTombstone = std::numeric_limits<OrderId>::max();

        [[nodiscard]] static std::size_t hash_id(OrderId id) noexcept;
        void rehash(std::size_t new_cap);

        std::vector<Entry> table_;
        std::size_t mask_{0};
        std::size_t size_{0};
        std::size_t tombstones_{0};
    };

    std::uint32_t alloc_node(const Order& order);
    void free_node(std::uint32_t idx) noexcept;

    template <typename BookT>
    void insert_resting(BookT& book, const Order& order);

    template <typename BookT>
    void unlink_node(BookT& book, Price price, std::uint32_t idx);

    template <typename OppositeBookT, typename PriceCrossedPred>
    void match_against(Order& incoming,
                       OppositeBookT& opposite_book,
                       PriceCrossedPred is_crossed,
                       std::vector<Trade>& out_trades);

    std::vector<OrderNode> pool_;
    std::uint32_t free_head_{kNullIdx};
    std::size_t active_orders_{0};

    BidBook bids_;
    AskBook asks_;
    FlatOrderIndex order_index_;
    TradeId next_trade_id_{1};
    std::vector<Trade> scratch_trades_;
};

} // namespace flashbook
