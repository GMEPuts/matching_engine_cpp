#pragma once

#include <concepts>
#include <cstdint>

#include <structs.hpp>   // Price

enum class Side { Bid, Ask };

template <class P>
concept SidePolicy = requires(Price a, Price b) {
    { P::more_aggressive(a, b) } -> std::same_as<bool>;
    { P::side } -> std::convertible_to<Side>;
    { P::step } -> std::convertible_to<int32_t>;
};

struct BidPolicy {
    static constexpr Side side = Side::Bid;
    static constexpr bool more_aggressive(Price a, Price b) noexcept { return a > b; }
    static constexpr int32_t step = -1; // worse bids are lower price
};

struct AskPolicy {
    static constexpr Side side = Side::Ask;
    static constexpr bool more_aggressive(Price a, Price b) noexcept { return a < b; }
    static constexpr int32_t step = 1; // worse asks are higher price
};

template <SidePolicy P>
constexpr bool crosses(Price in_px, Price rest_px) noexcept {
    return !P::more_aggressive(in_px, rest_px);
}
