#pragma once

#include <cstdint>

namespace flashbook {

using OrderId = std::uint64_t;
using TradeId = std::uint64_t;
// Integer tick representation avoids floating-point rounding errors in price comparisons.
using Price = std::int64_t;
using Quantity = std::uint64_t;
using Timestamp = std::uint64_t;

enum class Side : std::uint8_t {
    Buy,
    Sell
};

enum class OrderType : std::uint8_t {
    Limit,
    Market
};

enum class OrderStatus : std::uint8_t {
    New,
    PartiallyFilled,
    Filled,
    Cancelled,
    Rejected
};

} // namespace flashbook
