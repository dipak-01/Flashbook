#pragma once

#include "flashbook/types.hpp"

namespace flashbook {

struct Trade {
    TradeId id{0};
    OrderId buy_order_id{0};
    OrderId sell_order_id{0};
    Price price{0};
    Quantity quantity{0};
    Timestamp timestamp{0};
};

} // namespace flashbook
