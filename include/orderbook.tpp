#pragma once

// Out-of-line definitions for the templates and classes declared in orderbook.hpp.
// Included at the bottom of orderbook.hpp so callers only need <orderbook.hpp>.

// ===== OrderBookSide<P> =====

template <SidePolicy P>
OrderBookSide<P>::OrderBookSide(uint8_t tick_size_decimals) {
    size_t num_levels = pow10(tick_size_decimals) + 1; // 10^tick_size_decimals; // number of price levels based on tick size

    price_levels_.resize(num_levels); // default-constructs each PriceLevel

    best_price_ = NIL_PRICE; // 0 is a sentinel value indicating no best price yet
}

template <SidePolicy P>
void OrderBookSide<P>::tick_size_increase(uint8_t new_tick_size_decimals) {
    // slow path function to handle tick size increase
}

template <SidePolicy P>
void OrderBookSide<P>::tick_size_decrease(uint8_t new_tick_size_decimals) {
    // slow path function to handle tick size decrease
}

template <SidePolicy P>
Price OrderBookSide<P>::search_for_new_best_price() {
    Price p = best_price_;
    while (true) {
        if (price_levels_[p].head != NIL) return p;
        if constexpr (P::step < 0) {
            if (p == 0) break;          // check before decrementing to avoid unsigned wrap
        } else {
            if (p == price_levels_.size() - 1) break;
        }
        p = static_cast<Price>(p + P::step);
    }
    return NIL_PRICE;
}

template <SidePolicy P>
OrderPlaceResult OrderBookSide<P>::maker_order_cross(const PlaceOrderRequest& order_request, uint64_t match_timestamp, Sink& sink) {
    // handle maker order cross, match as ioc until we reach the order.price
    // then place if there is remaining size after filling the order.price level entirely

}

template <SidePolicy P>
OrderPlaceResult OrderBookSide<P>::IOC_cross(const PlaceOrderRequest& order_request, uint64_t match_timestamp, Sink& sink) {
    Size remaining_size = order_request.size;
    Price curr_best_price = best_price_;
    uint64_t notional = 0; // sum of price * fill_qty across all matched lots

    while (remaining_size > 0) {
        if (curr_best_price == NIL_PRICE || !crosses<P>(order_request.price, curr_best_price)) {
            break;
        }
        PriceLevel& best_level = price_levels_[curr_best_price];
        Idx head_idx = best_level.head;
        Order& head_order = order_pool_[head_idx];

        Size fill_amt = std::min(head_order.resting_size, remaining_size);
        notional += static_cast<uint64_t>(curr_best_price) * fill_amt;
        remaining_size -= fill_amt;

        if (fill_amt == head_order.resting_size) {
            // fully consumed this resting order
            // issue maker fill msg
            sink.add_fill(match_timestamp, uint64_t{0}, head_order.user_id, head_order.instrument_id,
                          TradeId{0} /* TODO: trade_id */, head_order.order_id, curr_best_price, fill_amt, head_order.is_long, false);
            // issue taker fill msg
            sink.add_fill(match_timestamp, uint64_t{0}, order_request.user_id, order_request.instrument_id,
                          TradeId{0} /* TODO: trade_id */, OrderId{0} /* TODO: taker order_id */,
                          curr_best_price, fill_amt, !head_order.is_long, true);

            // maker order update (status FILLED) is emitted by remove_limit_order
            remove_limit_order(head_order.order_id, OrderStatus::FILLED, match_timestamp, sink);

            if (best_level.head == NIL) {
                curr_best_price = search_for_new_best_price();
                if (curr_best_price == NIL_PRICE) break;
            }
        } else {
            // partial consumption of resting order, it stays on book

            head_order.resting_size -= fill_amt;
            best_level.total_size -= fill_amt;

            // issue maker order update w status partial fill
            sink.add_order(match_timestamp, uint64_t{0}, head_order.user_id, head_order.instrument_id,
                           OrderStatus::PARTIALLY_FILLED, head_order.order_id, curr_best_price,
                           head_order.original_size, head_order.resting_size, head_order.is_long);
            // issue maker fill msg
            sink.add_fill(match_timestamp, uint64_t{0}, head_order.user_id, head_order.instrument_id,
                          TradeId{0} /* TODO: trade_id */, head_order.order_id, curr_best_price,
                          fill_amt, head_order.is_long, false);
            // issue taker fill msg
            sink.add_fill(match_timestamp, uint64_t{0}, order_request.user_id, order_request.instrument_id,
                          TradeId{0} /* TODO: trade_id */, OrderId{0} /* TODO: taker order_id */,
                          curr_best_price, fill_amt, !head_order.is_long, true);

            // remaining_size is now 0, loop exits next check
        }
    }

    Size filled_size = order_request.size - remaining_size;
    if (filled_size == 0) {
        return OrderPlaceResult(order_request, match_timestamp, OrderId{0} /* TODO: taker order_id */,
                                0, 0, OrderStatus::CANCELED, OrderErrorCode::NONE, Price{0});
    }

    Price avg_fill_price = static_cast<Price>(notional / filled_size);
    return OrderPlaceResult(order_request, match_timestamp, OrderId{0} /* TODO: taker order_id */,
                            filled_size, remaining_size,
                            filled_size == order_request.size ? OrderStatus::FILLED : OrderStatus::PARTIALLY_FILLED,
                            OrderErrorCode::NONE, avg_fill_price);
}

template <SidePolicy P>
OrderPlaceResult OrderBookSide<P>::FOK_cross(const PlaceOrderRequest& order_request, uint64_t match_timestamp, Sink& sink) {
    // handle taker order cross, check if we can match until we reach the order.price
    // then cancel entire order if not fully filled, if fully filled then remove orders and return OrderPlaceResult with filled_size = order.original_size and resting_size = 0
}

template <SidePolicy P>
OrderPlaceResult OrderBookSide<P>::add_limit_order(const PlaceOrderRequest& order_request, OrderId order_id, uint64_t match_timestamp, Sink& sink) {
    // add order to order pool and update price level
    Order order{order_request, order_id, match_timestamp}; // build the resting order from the request
    Idx order_idx = order_pool_.alloc(); // allocate a new order in the order pool
    order_pool_[order_idx] = order; // place the order in the pool
    order_id_to_pool_idx_[order.order_id] = order_idx; // record id -> pool idx so remove/lookup can find it
    PriceLevel& level = price_levels_[order.price]; // get the price level for the order's price
    if (level.head == NIL) {
        // first order at this price level
        level.head = order_idx;
        level.tail = order_idx;
        if (best_price_ == NIL_PRICE || more_aggressive(order.price, best_price_)) {
            best_price_ = order.price; // update best price if this is the first order
        }
    } else {
        // append to the end of the linked list for this price level
        order_pool_[level.tail].next = order_idx;
        order_pool_[order_idx].prev = level.tail;
        level.tail = order_idx;
    }
    level.total_size += order.original_size;
    level.order_count += 1;

    // issue open order msg
    sink.add_order(match_timestamp, uint64_t{0}, order.user_id, order.instrument_id,
                   OrderStatus::OPEN, order.order_id, order.price, order.original_size, order.resting_size, order.is_long);
    return OrderPlaceResult(order_request, match_timestamp, order_id, 0, order_request.size,
                            OrderStatus::OPEN, OrderErrorCode::NONE, Price{0}); // filled_size = 0, resting_size = order size

}

template <SidePolicy P>
OrderCancelResult OrderBookSide<P>::remove_limit_order(const OrderId order_id, OrderStatus removal_status, uint64_t match_timestamp, Sink& sink) {
    // remove order from order pool and update price level
    auto it = order_id_to_pool_idx_.find(order_id);
    if (it == order_id_to_pool_idx_.end()) {
        return OrderCancelResult(order_id, match_timestamp, OrderStatus::REJECTED, OrderErrorCode::ORDER_NOT_FOUND); // order not found
    }
    Idx order_idx = it->second;
    Order& order = order_pool_[order_idx];
    PriceLevel& level = price_levels_[order.price];
    // remove order from linked list
    if (order.prev != NIL) {
        // not the head: splice it out from between prev and next
        order_pool_[order.prev].next = order.next;
        if (order.next != NIL) {
            order_pool_[order.next].prev = order.prev;
        } else {
            // this was the tail: prev becomes the new tail
            level.tail = order.prev;
        }
    } else {
        // check if this is the first and last order at this price level remaining
        if (order.next == NIL) {
            level.head = NIL;
            level.tail = NIL;
            // if this was the best price, we need to find the next best price
            if (order.price == best_price_) {
                best_price_ = search_for_new_best_price();
            }
        } else {
            level.head = order.next;
            order_pool_[order.next].prev = NIL;
        }

    }
    // issue order removal msg with caller-supplied status (CANCELED, FILLED, ...)
    // emit before free: reading `order` after free is use-after-free
    sink.add_order(match_timestamp, uint64_t{0}, order.user_id, order.instrument_id,
                   removal_status, order.order_id, order.price, order.original_size, order.resting_size, order.is_long);
    // update level bookkeeping while `order` is still live, then free
    level.total_size -= order.resting_size;
    level.order_count -= 1;
    order_pool_.free(order_idx); // free the order in the pool (returns slot to free list)
    order_id_to_pool_idx_.erase(it); // remove from map
    return OrderCancelResult(order_id, match_timestamp, removal_status, OrderErrorCode::NONE);
}

// ===== Orderbook =====

inline void Orderbook::on_tick_size_change(uint8_t new_tick_size_decimals) {
    // slow path function to handle tick size change
    size_t new_num_levels = pow10(new_tick_size_decimals) + 1; // 10^new_tick_size_decimals
    if (new_num_levels > num_levels) {
        bids.tick_size_increase(new_tick_size_decimals);
        asks.tick_size_increase(new_tick_size_decimals);
    } else if (new_num_levels < num_levels) {
        bids.tick_size_decrease(new_tick_size_decimals);
        asks.tick_size_decrease(new_tick_size_decimals);
    } else {
        // no change in tick size, do nothing
        return;
    }
    num_levels = new_num_levels;
    // if upgrading tick size, we need to reallocate price_levels_ and copy over pre existing valid levels
    // if downgrading tick size, we need to invalidate any orders that exist at price levels that are no longer valid
}

inline OrderPlaceResult Orderbook::on_place(const PlaceOrderRequest& order_request, Sink& sink) {
    // assumes the order already passed risk engine checks
    uint64_t match_timestamp = 0; // placeholder for match timestamp, should be set to current time in production
    switch (order_request.tif) {
        case TimeInForce::GTC:
            if (order_request.is_long) {
                // if more aggressive than best bid, check if crosses book
                if (crosses<BidPolicy>(order_request.price, asks.best_price())) {
                    // handle cross
                    if (order_request.is_post_only) {
                        // reject order
                        return OrderPlaceResult(order_request, match_timestamp, OrderId{0} /* TODO: taker order_id */,
                                0, 0, OrderStatus::REJECTED, OrderErrorCode::POST_ONLY_CROSSES_BOOK, Price{0});
                    } else {
                        // fill order as ioc against asks, if remaining size at order.price, place on book.
                        return asks.maker_order_cross(order_request, match_timestamp, sink);
                    }
                } else {
                    // place on bids
                    return bids.add_limit_order(order_request, OrderId{0} /* TODO: assign order_id */, match_timestamp, sink);
                }
            } else {
                // if more aggressive than best ask, check if crosses book
                if (crosses<AskPolicy>(order_request.price, bids.best_price())) {
                    // handle cross
                    if (order_request.is_post_only) {
                        // reject order
                        return OrderPlaceResult(order_request, match_timestamp, OrderId{0} /* TODO: taker order_id */,
                                0, 0, OrderStatus::REJECTED, OrderErrorCode::POST_ONLY_CROSSES_BOOK, Price{0});
                    } else {
                        // fill order as ioc against bids, if remaining size at order.price, place on book.
                        return bids.maker_order_cross(order_request, match_timestamp, sink);
                    }
                } else {
                    // place on asks
                    return asks.add_limit_order(order_request, OrderId{0} /* TODO: assign order_id */, match_timestamp, sink);
                }
            }
            break;
        case TimeInForce::IOC:
            // attempt to fill order immediately, cancel any unfilled portion
            if (order_request.is_long) {
                return asks.IOC_cross(order_request, match_timestamp, sink);
            } else {
                return bids.IOC_cross(order_request, match_timestamp, sink);
            }
            break;
        case TimeInForce::FOK:
            // attempt to fill order immediately, cancel entire order if not fully filled
            if (order_request.is_long) {
                return asks.FOK_cross(order_request, match_timestamp, sink);
            } else {
                return bids.FOK_cross(order_request, match_timestamp, sink);
            }
            break;
    }
}

inline OrderCancelResult Orderbook::on_cancel(const CancelOrderRequest& cancel_request, Sink& sink) {
    // cancel order on book
    uint64_t match_timestamp = 0; // placeholder for match timestamp, should be set to current time in production
    if (cancel_request.is_long) {
        return bids.remove_limit_order(cancel_request.order_id, OrderStatus::CANCELED, match_timestamp, sink); // match_timestamp placeholder
    } else {
        return asks.remove_limit_order(cancel_request.order_id, OrderStatus::CANCELED, match_timestamp, sink);
    }
}
