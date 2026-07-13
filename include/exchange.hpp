#pragma once

#include <cstdint>
#include <vector>

#include <event_sink.hpp>
#include <matching_engine.hpp>
#include <risk_engine.hpp>
#include <spsc.hpp>
#include <structs.hpp>
#include <constants.hpp>

class ExchangeCore {
    std::vector<MatchingEngineShard> matching_shards;
    RiskEngine risk_engine;
    Sink event_sink; // per-request batch: shards stage into it, risk bookkeeping reads it, then we flush
    SPSC<UserRequest, constants::IO_IN_QUEUE_CAP>& io_in_queue;
    SPSC<IoOutMessage, constants::IO_OUT_QUEUE_CAP>& io_out_queue;

    void handle_request(const UserRequest& request);
};
