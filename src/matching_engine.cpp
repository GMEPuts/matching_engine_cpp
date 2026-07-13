#include <matching_engine.hpp>

void MatchingEngineShard::on_place_request(const PlaceOrderRequest& request, Sink& sink) {
    size_t book_idx = request.instrument_id - base_id;
    Orderbook& book = orderbooks[book_idx];
    OrderPlaceResult res = book.on_place(request, sink);
    sink.add_place_response(std::move(res));
    // no flush here: ExchangeCore drains the sink after applying risk bookkeeping
}

void MatchingEngineShard::on_cancel_request(const CancelOrderRequest& request, Sink& sink) {
    size_t book_idx = request.instrument_id - base_id;
    Orderbook& book = orderbooks[book_idx];
    OrderCancelResult res = book.on_cancel(request, sink);
    sink.add_cancel_response(std::move(res));
    // no flush here: ExchangeCore drains the sink after applying risk bookkeeping
}
