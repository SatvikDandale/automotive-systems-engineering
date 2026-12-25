#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <thread>

// Bounded, lock-free Single-Producer Single-Consumer (SPSC) ring buffer.
// Capacity must be a power of 2 (usable slots = Capacity - 1).
// Zero heap allocations; safe for 1 writer thread + 1 reader thread.
template <typename T, std::size_t Capacity>
class SpscRing {
    static_assert((Capacity >= 2) && ((Capacity & (Capacity - 1)) == 0),
                  "Capacity must be a power of 2");

public:
    bool try_push(const T& item) noexcept {
        const std::size_t w = write_idx_.load(std::memory_order_relaxed);
        const std::size_t next_w = (w + 1) & kMask;

        // Acquire synchronizes with consumer's release store to read_idx_.
        if (next_w == read_idx_.load(std::memory_order_acquire)) {
            return false; // Full
        }
        buf_[w] = item;
        // Release ensures buf_[w] write is visible BEFORE consumer sees updated write_idx_.
        write_idx_.store(next_w, std::memory_order_release);
        return true;
    }

    bool try_pop(T& out) noexcept {
        const std::size_t r = read_idx_.load(std::memory_order_relaxed);

        // Acquire ensures we see buf_[r] written BEFORE producer's release store.
        if (r == write_idx_.load(std::memory_order_acquire)) {
            return false; // Empty
        }
        out = buf_[r];
        // Release ensures we finished reading buf_[r] BEFORE freeing the slot.
        read_idx_.store((r + 1) & kMask, std::memory_order_release);
        return true;
    }

private:
    static constexpr std::size_t kMask = Capacity - 1;

    // Separate cache lines (64 B) prevent false sharing between producer & consumer!
    alignas(64) std::atomic<std::size_t> write_idx_{0};
    alignas(64) std::atomic<std::size_t> read_idx_{0};
    alignas(64) std::array<T, Capacity> buf_{};
};

// --- Small False-Sharing Demo (Non-Automotive, Crystal Clear) ---
struct PackedCounters {
    std::atomic<uint64_t> a{0};
    std::atomic<uint64_t> b{0}; // Same 64-byte cache line as 'a'!
};

struct PaddedCounters {
    alignas(64) std::atomic<uint64_t> a{0};
    alignas(64) std::atomic<uint64_t> b{0}; // Separate 64-byte cache line!
};

template <typename CounterPair>
long long bench_pair(const char* label) {
#if defined(__SANITIZE_THREAD__)
    constexpr uint64_t kIters = 200'000; // Keep TSan verification fast!
#else
    constexpr uint64_t kIters = 20'000'000;
#endif
    CounterPair pair{};
    const auto t0 = std::chrono::steady_clock::now();

    std::thread t1([&] {
        for (uint64_t i = 0; i < kIters; ++i) {
            pair.a.fetch_add(1, std::memory_order_relaxed);
        }
    });
    std::thread t2([&] {
        for (uint64_t i = 0; i < kIters; ++i) {
            pair.b.fetch_add(1, std::memory_order_relaxed);
        }
    });
    t1.join();
    t2.join();

    const auto t1_end = std::chrono::steady_clock::now();
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(t1_end - t0).count();
    std::cout << label << ": " << ms << " ms (a=" << pair.a.load() << ")\n";
    return ms;
}

int main() {
    // 1. SPSC Ring correctness check under TSan
    constexpr uint64_t kCount = 200'000;
    SpscRing<uint64_t, 1024> ring{};
    uint64_t mismatches = 0;

    std::thread producer([&] {
        for (uint64_t i = 0; i < kCount; ++i) {
            while (!ring.try_push(i)) {
                std::this_thread::yield();
            }
        }
    });

    std::thread consumer([&] {
        for (uint64_t expected = 0; expected < kCount; ++expected) {
            uint64_t val = 0;
            while (!ring.try_pop(val)) {
                std::this_thread::yield();
            }
            if (val != expected) {
                ++mismatches;
            }
        }
    });

    producer.join();
    consumer.join();
    std::cout << "[SPSC] transferred=" << kCount << " mismatches=" << mismatches << '\n';

    // 2. False-sharing benchmark (run with -DENABLE_TSAN=OFF for real speed difference!)
    bench_pair<PackedCounters>("[Packed - false sharing]");
    bench_pair<PaddedCounters>("[Padded - alignas(64)  ]");

    return 0;
}
