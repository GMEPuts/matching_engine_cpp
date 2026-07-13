#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include <event_sink.hpp>
#include <order_pool.hpp>
#include <side_policy.hpp>
#include <structs.hpp>

constexpr long long pow10(int n) {
    long long res = 1;
    for (int i = 0; i < n; ++i) res *= 10;
    return res;
}

template <SidePolicy P>
class OrderBookSide {
    public:
        constexpr static Side side = P::side;
        constexpr static bool more_aggressive(Price a, Price b) noexcept { return P::more_aggressive(a, b); }

        OrderBookSide(uint8_t tick_size_decimals);
        ~OrderBookSide() = default;

        void tick_size_increase(uint8_t new_tick_size_decimals);
        void tick_size_decrease(uint8_t new_tick_size_decimals);

        Price search_for_new_best_price();

        OrderPlaceResult maker_order_cross(const PlaceOrderRequest& order_request, uint64_t match_timestamp, Sink& sink);
        OrderPlaceResult IOC_cross(const PlaceOrderRequest& order_request, uint64_t match_timestamp, Sink& sink);
        OrderPlaceResult FOK_cross(const PlaceOrderRequest& order_request, uint64_t match_timestamp, Sink& sink);

        OrderPlaceResult add_limit_order(const PlaceOrderRequest& order_request, OrderId order_id, uint64_t match_timestamp, Sink& sink);
        OrderCancelResult remove_limit_order(const OrderId order_id, OrderStatus removal_status, uint64_t match_timestamp, Sink& sink);

        Price best_price() const noexcept { return best_price_; }

        // array of price levels on tick size grid
        // reference to pool of orders shared for both sides of the order book
        // unordered map of order_id to order pool idx for O(1) lookup
        // best bid/ask price level for O(1) access to best price level
    private:
        std::vector<PriceLevel> price_levels_;
        OrderPool order_pool_; // slab storage for orders
        std::unordered_map<OrderId, size_t> order_id_to_pool_idx_; // map of order_id to order pool index for O(1) lookup
        Price best_price_;
};

class Orderbook {
    public:

        OrderBookSide<BidPolicy> bids;
        OrderBookSide<AskPolicy> asks;
        InstrumentId instrument_id;
        uint8_t tick_size_decimals;
        size_t num_levels;

        void on_tick_size_change(uint8_t new_tick_size_decimals);
        OrderPlaceResult on_place(const PlaceOrderRequest& order_request, Sink& sink);
        OrderCancelResult on_cancel(const CancelOrderRequest& cancel_request, Sink& sink);
};

#include "orderbook.tpp"
