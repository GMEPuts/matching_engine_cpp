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

    bool empty() const {
        return head_.load(std::memory_order_acquire) ==
               tail_.load(std::memory_order_acquire);
    }

private:
    alignas(64) std::atomic<uint64_t> head_{0};
    alignas(64) std::atomic<uint64_t> tail_{0};
    alignas(64) std::array<T, N> buf_;
};