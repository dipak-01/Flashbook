#pragma once

#include "flashbook/order.hpp"
#include "flashbook/order_book.hpp"
#include "flashbook/trade.hpp"
#include "flashbook/types.hpp"

#include <vector>

namespace flashbook {

struct SubmitResult {
    OrderStatus status{OrderStatus::Rejected};
    Quantity filled_quantity{0};
    Quantity remaining_quantity{0};
    std::vector<Trade> trades;
};

class MatchingEngine {
public:
    MatchingEngine() = default;

    // Submits a new order (Limit or Market) to the matching engine.
    SubmitResult submit_order(Order order);

    // Cancels a resting order by ID. Returns false if not found.
    bool cancel_order(OrderId id);

    [[nodiscard]] const OrderBook& book() const noexcept { return book_; }
    [[nodiscard]] TradeId trade_count() const noexcept { return next_trade_id_ - 1; }

private:
    template <typename OppositeBookT, typename PriceCrossedPred>
    void match_against(Order& incoming,
                       OppositeBookT& opposite_book,
                       PriceCrossedPred is_crossed,
                       std::vector<Trade>& trades);

    OrderBook book_;
    TradeId next_trade_id_{1};
};

} // namespace flashbook
