#include "flashbook/matching_engine.hpp"

#include <algorithm>

namespace flashbook {

template <typename OppositeBookT, typename PriceCrossedPred>
void MatchingEngine::match_against(Order& incoming,
                                   OppositeBookT& opposite_book,
                                   PriceCrossedPred is_crossed,
                                   std::vector<Trade>& trades) {
    while (incoming.remaining_quantity > 0 && !opposite_book.empty()) {
        auto level_it = opposite_book.begin();
        const Price level_price = level_it->first;
        if (!is_crossed(level_price)) {
            break;
        }

        auto& queue = level_it->second;
        while (incoming.remaining_quantity > 0 && !queue.empty()) {
            Order& resting = queue.front();
            const Quantity fill_qty =
                std::min(incoming.remaining_quantity, resting.remaining_quantity);

            incoming.remaining_quantity -= fill_qty;
            resting.remaining_quantity -= fill_qty;

            const OrderId buy_id =
                (incoming.side == Side::Buy) ? incoming.id : resting.id;
            const OrderId sell_id =
                (incoming.side == Side::Sell) ? incoming.id : resting.id;

            trades.push_back(Trade{
                next_trade_id_++,
                buy_id,
                sell_id,
                level_price, // Resting order's price determines execution price.
                fill_qty,
                incoming.timestamp
            });

            if (resting.remaining_quantity == 0) {
                resting.status = OrderStatus::Filled;
                book_.order_index_.erase(resting.id);
                queue.pop_front();
            } else {
                resting.status = OrderStatus::PartiallyFilled;
            }
        }

        if (queue.empty()) {
            opposite_book.erase(level_it);
        }
    }
}

SubmitResult MatchingEngine::submit_order(Order order) {
    SubmitResult result;
    if (!order.is_valid() || book_.has_order(order.id)) {
        result.status = OrderStatus::Rejected;
        result.remaining_quantity = order.quantity;
        return result;
    }

    order.remaining_quantity = order.quantity;
    order.status = OrderStatus::New;

    if (order.type == OrderType::Market) {
        auto always_cross = [](Price) { return true; };
        if (order.side == Side::Buy) {
            match_against(order, book_.asks_, always_cross, result.trades);
        } else {
            match_against(order, book_.bids_, always_cross, result.trades);
        }
    } else if (order.side == Side::Buy) {
        const Price limit_price = order.price;
        match_against(
            order,
            book_.asks_,
            [limit_price](Price ask_price) { return ask_price <= limit_price; },
            result.trades);
    } else {
        const Price limit_price = order.price;
        match_against(
            order,
            book_.bids_,
            [limit_price](Price bid_price) { return bid_price >= limit_price; },
            result.trades);
    }

    result.filled_quantity = order.filled_quantity();
    result.remaining_quantity = order.remaining_quantity;

    if (order.remaining_quantity == 0) {
        order.status = OrderStatus::Filled;
        result.status = OrderStatus::Filled;
    } else if (order.type == OrderType::Market) {
        // Unfilled market order remainder never rests in the book.
        order.status = (result.filled_quantity > 0)
                           ? OrderStatus::PartiallyFilled
                           : OrderStatus::Cancelled;
        result.status = order.status;
    } else {
        order.status = (result.filled_quantity > 0)
                           ? OrderStatus::PartiallyFilled
                           : OrderStatus::New;
        result.status = order.status;
        book_.add_order(order);
    }

    return result;
}

bool MatchingEngine::cancel_order(OrderId id) {
    return book_.cancel_order(id);
}

} // namespace flashbook
