#pragma once
#include <cstddef>

namespace constants {
    // Max events one on_place / on_cancel can stage before flushing to the IO queue.
    inline constexpr std::size_t EVENT_SINK_CAP = 256;

    // SPSC queue depths between the exchange core and the IO thread.
    inline constexpr std::size_t IO_IN_QUEUE_CAP  = 1024;
    inline constexpr std::size_t IO_OUT_QUEUE_CAP = 1024;

    // Number of order books (instruments) owned by a single matching-engine shard.
    // Fixes the inline std::array<Orderbook, N> size at compile time. Tune as needed.
    inline constexpr std::size_t BOOKS_PER_SHARD = 64;
}
