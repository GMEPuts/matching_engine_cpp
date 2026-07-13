#include <exchange.hpp>

// core logic : pop requests from io thread ->
// risk engine ->
// have matching shard handle place / cancel reqs ->
// do any bookkeeping on fills / order updates (in the event sink) for users ->
// report public and private messages via udp multicast and fix ->
// handoff messages to io to serialize and send to clients
void ExchangeCore::handle_request(const UserRequest& request) {
    uint64_t match_ts = 0;

    // One batch per request: stage everything here, apply risk bookkeeping, then publish.
    // NOTE: reset drops anything a previous flush failed to publish (queue full) — revisit
    // once backpressure handling is designed.
    event_sink.reset();

    switch (request.type) {
        case RequestType::PLACE: {
            OrderRiskCheckResult res = risk_engine.check_order_request(request.payload.place);
            if (!res.success) {
                // rejected pre-match: no book activity, just stage the ack
                event_sink.add_place_response(request.payload.place, match_ts, OrderId{0} /* TODO: order_id */,
                                              Size{0}, Size{0}, OrderStatus::REJECTED, res.error_code, Price{0});
            } else {
                matching_shards[0].on_place_request(request.payload.place, event_sink);
            }
            break;
        }
        case RequestType::CANCEL: {
            matching_shards[0].on_cancel_request(request.payload.cancel, event_sink);
            break;
        }
        default:
            return;
    }

    for (std::size_t i = 0; i < event_sink.count; ++i) {
        IoOutMessage& msg = event_sink.msgs[i];
        switch (msg.type) {
            case OutMsgType::UserFill: {
                // update the user's net position and cash/reserved for this fill.
                risk_engine.bookkeeping(msg.payload.fill_msg);
                break;
            }
            case OutMsgType::UserOrder: {
                // adjust reserved/available on OPEN / CANCELED (and track the resting order).
                risk_engine.bookkeeping(msg.payload.order_msg);
                break;
            }
            default:
                break;
        }
    }
    event_sink.flush(io_out_queue);
}
