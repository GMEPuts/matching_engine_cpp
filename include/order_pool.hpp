#pragma once

#include <cstdint>
#include <limits>
#include <vector>

#include <structs.hpp>   // Order, Idx, Price, Size

inline constexpr Idx   NIL       = ~Idx{0};
inline constexpr Price NIL_PRICE = std::numeric_limits<Price>::max();

struct PriceLevel {
    Size          total_size;
    Idx           head = NIL;     // oldest → next to fill (FIFO front)
    Idx           tail = NIL;     // newest
    std::uint32_t order_count;

    PriceLevel() : total_size(0), head(NIL), tail(NIL), order_count(0) {}
};

class OrderPool {              // the "contiguous collection"
    std::vector<Order> slots_;
    Idx free_ = NIL;
public:
    Idx alloc() {
        if (free_ != NIL) { Idx i = free_; free_ = slots_[i].next; return i; }
        slots_.push_back({}); return Idx(slots_.size() - 1);
    }
    void free(Idx i) { slots_[i].next = free_; free_ = i; }
    Order&       operator[](Idx i)       noexcept { return slots_[i]; }
    const Order& operator[](Idx i) const noexcept { return slots_[i]; }
};
