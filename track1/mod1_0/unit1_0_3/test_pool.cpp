#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <gtest/gtest.h>
#include <new>

// Global hook to count unexpected heap allocations inside hot paths.
static std::size_t g_new_calls = 0;

void* operator new(std::size_t size) {
    ++g_new_calls;
    void* p = std::malloc(size);
    if (!p) {
        throw std::bad_alloc();
    }
    return p;
}

void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

// Simple fixed-capacity static pool (Mode 2: fill in the TODOs!).
// Not thread-safe; meant to illustrate zero-heap-allocation storage.
template <typename T, std::size_t N>
class FixedPool {
public:
    T* acquire() noexcept {
        for (std::size_t i = 0; i < N; ++i) {
            if (!used_[i]) {
                /* TODO: mark slot i as used and return pointer to slots_[i] */
            }
        }
        return nullptr; // Pool exhausted — fail explicitly, never malloc!
    }

    void release(T* ptr) noexcept {
        if (ptr == nullptr) {
            return;
        }
        for (std::size_t i = 0; i < N; ++i) {
            if (/* TODO: check if ptr equals address of slots_[i] */) {
                /* TODO: mark slot i as free */
                return;
            }
        }
    }

    [[nodiscard]] std::size_t used_count() const noexcept {
        std::size_t count = 0;
        for (bool u : used_) {
            if (u) {
                ++count;
            }
        }
        return count;
    }

private:
    std::array<T, N> slots_{};
    std::array<bool, N> used_{};
};

TEST(FixedPoolTest, AcquireReleaseWithoutHeapAlloc) {
    FixedPool<int32_t, 2> pool;
    const std::size_t before_new = g_new_calls;

    int32_t* a = pool.acquire();
    int32_t* b = pool.acquire();
    ASSERT_NE(a, nullptr);
    ASSERT_NE(b, nullptr);
    EXPECT_EQ(pool.acquire(), nullptr); // Full!
    EXPECT_EQ(pool.used_count(), 2U);

    pool.release(a);
    EXPECT_EQ(pool.used_count(), 1U);
    EXPECT_NE(pool.acquire(), nullptr);

    // Hot-path proof: zero calls to operator new!
    EXPECT_EQ(g_new_calls, before_new);
}
