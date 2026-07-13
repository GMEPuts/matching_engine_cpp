#pragma once

#include <cstdint>
#include <array>
#include <utility>

// all timestamps are in micros

using Price = uint64_t;
using Size = uint64_t;
using SignedSize = int64_t;
using InstrumentId = uint64_t;
using ClientOrderId = uint64_t;
using OrderId = uint64_t;
using TradeId = uint64_t;
using UserId = uint64_t;
using Idx = uint32_t;

enum class TimeInForce : uint8_t {
    GTC = 0,
    IOC = 1,
    FOK = 2,
};

enum class OrderStatus : uint8_t {
    OPEN = 0,
    PARTIALLY_FILLED = 1,
    FILLED = 2,
    CANCELED = 3,
    REJECTED = 4,
    EXPIRED = 5,
    ERROR = 6,
};

enum class OrderErrorCode : uint8_t {
    NONE = 0,
    INVALID_PRICE = 1,
    INVALID_SIZE = 2,
    INVALID_TIF = 3,
    INVALID_ORDER_ID = 4,
    ORDER_NOT_FOUND = 5,
    POST_ONLY_CROSSES_BOOK = 6,
    IOC_NO_CROSS = 7,
    FOK_NO_FULL_FILL = 8,
    INSUFFICIENT_BALANCE = 9,
    PAST_EXPIRATION = 10,
    USER_NOT_FOUND = 11,
};


// ===== REQUESTS =====
struct PlaceOrderRequest {
    UserId user_id;
    ClientOrderId client_order_id;
    InstrumentId instrument_id;
    Price price;
    Size size;
    TimeInForce tif;
    bool is_long;
    bool is_post_only;
    bool is_reduce_only;
};

struct CancelOrderRequest {
    UserId user_id;
    OrderId order_id;
    ClientOrderId client_order_id;
    InstrumentId instrument_id;
    bool is_long;
};

enum class RequestType : uint8_t {
    PLACE = 0,
    CANCEL = 1, 
    UNKNOWN = 2
};

struct alignas(64) UserRequest {
    RequestType type = RequestType::UNKNOWN;
    
    union {
        PlaceOrderRequest place;
        CancelOrderRequest cancel;
    } payload;
};

// ===== RESPONSES (ACKS) =====
struct OrderPlaceResult {
    UserId user_id;
    InstrumentId instrument_id;
    ClientOrderId client_order_id;
    OrderId order_id;
    uint64_t match_timestamp;
    Size filled_size;
    Size resting_size;
    Price avg_fill_price;
    OrderStatus status;
    OrderErrorCode error_code;

    // trivial default ctor (members left uninitialized) so IoOutMessage's union — and thus
    // EventSink's slot array — is default-constructible; slots aren't read until written.
    OrderPlaceResult() = default;

    OrderPlaceResult(const PlaceOrderRequest& req,
                     uint64_t ts,
                     OrderId oid,
                     Size filled,
                     Size resting,
                     OrderStatus s,
                     OrderErrorCode ec,
                     Price avg_price)
        : user_id(req.user_id)
        , instrument_id(req.instrument_id)
        , client_order_id(req.client_order_id)
        , order_id(oid)
        , match_timestamp(ts)
        , filled_size(filled)
        , resting_size(resting)
        , avg_fill_price(avg_price)
        , status(s)
        , error_code(ec)
    {}
};



struct Order; // forward declaration for the order-based constructor below

struct OrderCancelResult {
    UserId user_id;
    InstrumentId instrument_id;
    ClientOrderId client_order_id;
    OrderId order_id;
    uint64_t match_timestamp;
    OrderStatus status;
    OrderErrorCode error_code;

    // trivial default ctor (see OrderPlaceResult) — keeps the IoOutMessage union default-constructible
    OrderCancelResult() = default;

    // order not on the book: identity unknown beyond the id we were asked to cancel
    OrderCancelResult(OrderId oid, uint64_t ts, OrderStatus s, OrderErrorCode ec)
        : user_id(0)
        , instrument_id(0)
        , client_order_id(0)
        , order_id(oid)
        , match_timestamp(ts)
        , status(s)
        , error_code(ec)
    {}

    // built from the resting order being removed (full identity) — defined after Order below
    OrderCancelResult(const Order& o, uint64_t ts, OrderStatus s, OrderErrorCode ec);
};

// ===== INTERNAL STRUCTS =====
struct Order {
    uint64_t match_timestamp;
    UserId user_id;
    ClientOrderId client_order_id;
    OrderId order_id;
    InstrumentId instrument_id;
    Price price;
    Size original_size;
    Size resting_size;
    TimeInForce tif;
    bool is_long;
    bool is_post_only;
    bool is_reduce_only;
    Idx prev = ~Idx{0}; // for linked list in order pool
    Idx next = ~Idx{0}; // for linked list in order pool

    Order() = default;

    // convenience: build a resting Order from an incoming request.
    // order_id and match_ts are assigned by the engine (not present in the request).
    Order(const PlaceOrderRequest& req, OrderId oid, uint64_t match_ts)
        : match_timestamp(match_ts)
        , user_id(req.user_id)
        , client_order_id(req.client_order_id)
        , order_id(oid)
        , instrument_id(req.instrument_id)
        , price(req.price)
        , original_size(req.size)
        , resting_size(req.size)
        , tif(req.tif)
        , is_long(req.is_long)
        , is_post_only(req.is_post_only)
        , is_reduce_only(req.is_reduce_only)
    {}
};

inline OrderCancelResult::OrderCancelResult(const Order& o, uint64_t ts,
                                            OrderStatus s, OrderErrorCode ec)
    : user_id(o.user_id)
    , instrument_id(o.instrument_id)
    , client_order_id(o.client_order_id)
    , order_id(o.order_id)
    , match_timestamp(ts)
    , status(s)
    , error_code(ec)
{}

// ===== User FIX / WS Message structs =====
struct UserOrderMsg {
    uint64_t match_timestamp;
    uint64_t wire_timestamp;
    UserId user_id;
    InstrumentId instrument_id;
    OrderStatus status;
    OrderId order_id;
    Price price;
    Size original_size;
    Size resting_size;
    bool is_long;
};

struct UserFillMsg {
    uint64_t match_timestamp;
    uint64_t wire_timestamp;
    UserId user_id;
    InstrumentId instrument_id;
    TradeId trade_id;
    OrderId order_id;
    Price price;
    Size size;
    bool is_long;
    bool is_taker;
};

// ===== Public Market Data Structs =====
struct PublicTradeMsg {
    uint64_t match_timestamp;
    uint64_t wire_timestamp;
    TradeId trade_id;
    InstrumentId instrument_id;
    Price price;
    Size size;
    bool is_buyer_maker;
};

struct BbaMsg {
    uint64_t match_timestamp;
    uint64_t wire_timestamp;
    InstrumentId instrument_id;
    Price best_bid_price;
    Price best_ask_price;
    Size best_bid_size;
    Size best_ask_size;
};


struct MktPriceLevel {
    Price price;
    Size size;
};

template <size_t MAX_BATCH_SIZE>
struct OrderbookUpdateBatch {
    uint64_t match_timestamp;
    uint64_t wire_timestamp;
    InstrumentId instrument_id;
    uint8_t num_bid_updates;
    uint8_t num_ask_updates;
    std::array<MktPriceLevel, MAX_BATCH_SIZE> bid_updates;
    std::array<MktPriceLevel, MAX_BATCH_SIZE> ask_updates;
};

enum class OutMsgType : uint8_t {
    PlaceResponse = 1,
    CancelResponse = 2,
    UserOrder = 3,
    UserFill = 4,
    PublicTrade = 5,
    Bba = 6,
    Unknown = 7
};

struct alignas(64) IoOutMessage {
    OutMsgType type = OutMsgType::Unknown;

    union {
        OrderPlaceResult place_result;
        OrderCancelResult cancel_result;
        UserOrderMsg order_msg;
        UserFillMsg fill_msg;
        PublicTradeMsg trade_msg;
        BbaMsg bba_msg;
    } payload;
};

// Builders that stamp a result into an IoOutMessage and return it by value, so it
// can be pushed straight onto the IO out-queue. Same forwarding style as the
// EventSink::add_* helpers, minus the staging buffer.
template <typename... A>
inline IoOutMessage make_place_response(A&&... a) {
    // parens (not braces) on the result: direct-init allows the same numeric
    // conversions the hand-written call sites rely on; braces would reject them.
    return IoOutMessage{ OutMsgType::PlaceResponse,
                         { OrderPlaceResult(std::forward<A>(a)...) } };
}

template <typename... A>
inline IoOutMessage make_cancel_response(A&&... a) {
    return IoOutMessage{ OutMsgType::CancelResponse,
                         { .cancel_result = OrderCancelResult(std::forward<A>(a)...) } };
}
