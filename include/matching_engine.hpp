#pragma once

#include <array>
#include <cstddef>

#include <constants.hpp>
#include <event_sink.hpp>
#include <orderbook.hpp>
#include <structs.hpp>

// order request ingress -> risk engine -> matching engine -> order book -> execution

// shard of matching engine
class MatchingEngineShard {
    public:
        // Stage this request's user/fill messages plus the place/cancel ack into `sink`.
        // The caller (ExchangeCore) owns the sink, applies risk bookkeeping, then flushes.
        void on_place_request(const PlaceOrderRequest& request, Sink& sink);
        void on_cancel_request(const CancelOrderRequest& request, Sink& sink);
    private:
        InstrumentId base_id; // reserved base id for this shard (e.g. 0, 1000, 2000, etc.)
        std::array<Orderbook, constants::BOOKS_PER_SHARD> orderbooks; // order books for instruments in this shard
};
