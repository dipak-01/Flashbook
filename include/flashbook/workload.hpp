#pragma once

#include "flashbook/order.hpp"
#include "flashbook/types.hpp"

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace flashbook {

struct WorkloadConfig {
    std::size_t num_events{100'000};
    double buy_probability{0.5};
    double cancel_ratio{0.2};
    double market_order_ratio{0.05};
    Price mid_price{10'000};
    Price half_spread_ticks{50};
    Quantity min_qty{1};
    Quantity max_qty{100};
    std::uint64_t seed{42};
};

struct WorkloadEvent {
    enum class Kind : std::uint8_t { Submit, Cancel };

    Kind kind{Kind::Submit};
    Order order{};
    OrderId cancel_id{0};
};

class WorkloadGenerator {
public:
    static std::vector<WorkloadEvent> generate(const WorkloadConfig& cfg) {
        std::vector<WorkloadEvent> events;
        events.reserve(cfg.num_events);

        std::mt19937_64 rng(cfg.seed);
        std::uniform_real_distribution<double> uni(0.0, 1.0);
        std::normal_distribution<double> price_offset(
            0.0, static_cast<double>(cfg.half_spread_ticks) / 2.0);
        std::uniform_int_distribution<Quantity> qty_dist(cfg.min_qty, cfg.max_qty);

        std::vector<OrderId> active_ids;
        active_ids.reserve(cfg.num_events);

        OrderId next_id = 1;
        for (std::size_t i = 0; i < cfg.num_events; ++i) {
            if (!active_ids.empty() && uni(rng) < cfg.cancel_ratio) {
                std::uniform_int_distribution<std::size_t> pick(0, active_ids.size() - 1);
                const std::size_t idx = pick(rng);
                const OrderId cid = active_ids[idx];
                active_ids[idx] = active_ids.back();
                active_ids.pop_back();

                WorkloadEvent ev;
                ev.kind = WorkloadEvent::Kind::Cancel;
                ev.cancel_id = cid;
                events.push_back(ev);
                continue;
            }

            const Side side = (uni(rng) < cfg.buy_probability) ? Side::Buy : Side::Sell;
            const bool is_market = (uni(rng) < cfg.market_order_ratio);
            const OrderType type = is_market ? OrderType::Market : OrderType::Limit;

            Price price = 0;
            if (!is_market) {
                const auto offset = static_cast<Price>(price_offset(rng));
                // Bias buys slightly below/around mid and sells slightly above/around mid.
                const Price side_bias = (side == Side::Buy) ? -2 : 2;
                price = std::max<Price>(1, cfg.mid_price + side_bias + offset);
            }

            const OrderId id = next_id++;
            if (!is_market) {
                active_ids.push_back(id);
            }

            WorkloadEvent ev;
            ev.kind = WorkloadEvent::Kind::Submit;
            ev.order = Order{id, side, type, price, qty_dist(rng), i + 1};
            events.push_back(ev);
        }

        return events;
    }
};

} // namespace flashbook
