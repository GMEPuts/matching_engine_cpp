#pragma once

#include <atomic>
#include <array>
#include <cstdint>
#include <cstddef>
#include <utility>

template <typename T, std::size_t N>
class SPSC {
    static_assert(N > 1);
    static_assert((N & (N - 1)) == 0, "N must be power of two");

    static constexpr std::size_t MASK = N - 1;

public:
    SPSC() = default;

    SPSC(const SPSC&) = delete;
    SPSC& operator=(const SPSC&) = delete;
    SPSC(SPSC&&) = delete;
    SPSC& operator=(SPSC&&) = delete;

    bool push(T&& val) {
        const uint64_t h = head_.load(std::memory_order_relaxed);
        const uint64_t t = tail_.load(std::memory_order_acquire);

        // Capacity is N - 1.
        if (h - t == N - 1) {
            return false;
        }

        buf_[h & MASK] = std::move(val);
        head_.store(h + 1, std::memory_order_release);
        return true;
    }

    bool pop(T& out) {
        const uint64_t t = tail_.load(std::memory_order_relaxed);
        const uint64_t h = head_.load(std::memory_order_acquire);

        if (h == t) {
            return false;
        }

        out = std::move(buf_[t & MASK]);
        tail_.store(t + 1, std::memory_order_release);
        return true;
    }

    // ===== Batched producer API =====
    // producer-only: free slots available right now
    std::size_t writable() const {
        const uint64_t h = head_.load(std::memory_order_relaxed);
        const uint64_t t = tail_.load(std::memory_order_acquire);
        return (N - 1) - static_cast<std::size_t>(h - t);
    }

    // producer-only: i-th slot ahead of head (written, not yet published)
    T& write_slot(std::size_t i) {
        const uint64_t h = head_.load(std::memory_order_relaxed);
        return buf_[(h + i) & MASK];
    }

    // producer-only: publish n written slots with one release
    void commit(std::size_t n) {
        const uint64_t h = head_.load(std::memory_order_relaxed);
        head_.store(h + n, std::memory_order_release);
    }

    bool empty() const {
        return head_.load(std::memory_order_acquire) ==
               tail_.load(std::memory_order_acquire);
    }

private:
    alignas(64) std::atomic<uint64_t> head_{0};
    alignas(64) std::atomic<uint64_t> tail_{0};
    alignas(64) std::array<T, N> buf_;
};