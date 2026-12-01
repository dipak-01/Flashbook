#pragma once

#include "flashbook/types.hpp"

namespace flashbook {

struct Order {
    OrderId id{0};
    Side side{Side::Buy};
    OrderType type{OrderType::Limit};
    Price price{0};
    Quantity quantity{0};
    Quantity remaining_quantity{0};
    Timestamp timestamp{0};
    OrderStatus status{OrderStatus::New};

    Order() = default;

    Order(OrderId id_,
          Side side_,
          OrderType type_,
          Price price_,
          Quantity quantity_,
          Timestamp timestamp_ = 0)
        : id(id_),
          side(side_),
          type(type_),
          price(price_),
          quantity(quantity_),
          remaining_quantity(quantity_),
          timestamp(timestamp_),
          status(OrderStatus::New) {}

    [[nodiscard]] bool is_valid() const noexcept {
        if (id == 0 || quantity == 0) {
            return false;
        }
        if (type == OrderType::Limit && price <= 0) {
            return false;
        }
        return true;
    }

    [[nodiscard]] Quantity filled_quantity() const noexcept {
        return quantity - remaining_quantity;
    }

    [[nodiscard]] bool is_filled() const noexcept {
        return remaining_quantity == 0;
    }
};

} // namespace flashbook
