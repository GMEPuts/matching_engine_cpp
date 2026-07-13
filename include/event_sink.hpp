#pragma once

#include <array>
#include <structs.hpp>
#include <constants.hpp>
#include <cstddef>
#include <utility>

template <std::size_t CAP>
struct EventSink {
    std::array<IoOutMessage, CAP> msgs;
    std::size_t count = 0;

    // call once at the start of each on_place / on_cancel
    void reset() noexcept { count = 0; }

    // raw escape hatch: grab the next slot and fill it yourself
    IoOutMessage& next() { return msgs[count++]; }

    template <typename... A>
    void add_place_response(A&&... a) {
        IoOutMessage& m = msgs[count++];
        m.type = OutMsgType::PlaceResponse;
        m.payload.place_result = OrderPlaceResult{std::forward<A>(a)...};
    }

    template <typename... A>
    void add_cancel_response(A&&... a) {
        IoOutMessage& m = msgs[count++];
        m.type = OutMsgType::CancelResponse;
        m.payload.cancel_result = OrderCancelResult{std::forward<A>(a)...};
    }

    template <typename... A>
    void add_order(A&&... a) {
        IoOutMessage& m = msgs[count++];
        m.type = OutMsgType::UserOrder;
        m.payload.order_msg = UserOrderMsg{std::forward<A>(a)...};
    }

    template <typename... A>
    void add_fill(A&&... a) {
        IoOutMessage& m = msgs[count++];
        m.type = OutMsgType::UserFill;
        m.payload.fill_msg = UserFillMsg{std::forward<A>(a)...};
    }

    template <typename... A>
    void add_trade(A&&... a) {
        IoOutMessage& m = msgs[count++];
        m.type = OutMsgType::PublicTrade;
        m.payload.trade_msg = PublicTradeMsg{std::forward<A>(a)...};
    }

    // Drain the whole batch into the queue with a single release.
    // All-or-nothing: if the queue can't fit `count`, writes nothing and
    // returns false, leaving the sink intact to retry on the next event.
    template <typename Queue>
    bool flush(Queue& q) {
        if (q.writable() < count) return false;
        for (std::size_t i = 0; i < count; ++i) {
            q.write_slot(i) = msgs[i];
        }
        q.commit(count);
        reset();
        return true;
    }
};

// Default sink sized from the constants file, so call sites don't hard-code a size.
using Sink = EventSink<constants::EVENT_SINK_CAP>;
