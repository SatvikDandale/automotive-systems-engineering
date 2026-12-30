// Unit 1.4.3 — Domain A (Safety/RT Partition) Periodic Latency Probe
// Compiled statically on WSL2 x86_64 so it runs inside Alpine/any x86_64 Linux guest:
//   g++ -std=c++17 -O2 -static -Wall -Wextra -Wconversion -Werror \
//       rt_domain_a.cpp -o share/rt_domain_a -pthread
//
// Measures wakeup latency of a 10 ms SCHED_FIFO + mlockall periodic control loop
// inside Domain A while Domain B runs stress floods or kernel panics.

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <sched.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <time.h>
#include <vector>

namespace {

constexpr uint64_t kNsPerSec = 1'000'000'000ULL;
constexpr uint64_t kPeriodNs = 10'000'000ULL; // 10 ms (100 Hz)
constexpr std::size_t kWarmupIters = 20;
constexpr std::size_t kMeasureIters = 1000;   // ~10 seconds total

uint64_t timespec_to_ns(const timespec& ts) noexcept {
    return static_cast<uint64_t>(ts.tv_sec) * kNsPerSec +
           static_cast<uint64_t>(ts.tv_nsec);
}

timespec ns_to_timespec(uint64_t ns) noexcept {
    timespec ts{};
    ts.tv_sec = static_cast<time_t>(ns / kNsPerSec);
    ts.tv_nsec = static_cast<long>(ns % kNsPerSec);
    return ts;
}

// Helper: read monotonic clock (never jumps on NTP/wall-clock adjustments).
uint64_t now_ns() noexcept {
    timespec ts{};
    ::clock_gettime(CLOCK_MONOTONIC, &ts);
    return timespec_to_ns(ts);
}

// Pre-fault 8 KB of stack before the timed loop (mlockall locks mapped pages,
// but untouched stack pages below SP only fault in on first write; `volatile` stops -O2 from deleting it).
__attribute__((noinline)) void prefault_stack() noexcept {
    volatile char buf[8192];
    for (std::size_t i = 0; i < sizeof(buf); i += 4096) {
        buf[i] = 0;
    }
}

// Return the p-th percentile (e.g., p=0.99 for p99) from an already-sorted vector.
int64_t percentile(const std::vector<int64_t>& sorted, double p) noexcept {
    if (sorted.empty()) return 0;
    const auto idx = static_cast<std::size_t>(
        p * static_cast<double>(sorted.size() - 1));
    return sorted[idx];
}

} // namespace

int main() {
    // 1. Report timer granularity (clock_getres) so we know our measurement floor.
    timespec res{};
    ::clock_getres(CLOCK_MONOTONIC, &res);
    std::cout << "CLOCK_MONOTONIC res_ns=" << timespec_to_ns(res) << '\n';

    // 2. Lock RAM pages + pre-fault stack so guest page faults cannot masquerade as cross-VM interference.
    if (::mlockall(MCL_CURRENT | MCL_FUTURE) != 0) {
        std::cerr << "WARNING: mlockall failed: " << std::strerror(errno) << '\n';
    }
    prefault_stack();

    // 3. Pin to guest vCPU 0 (CPU_ZERO/CPU_SET bitmask) and set SCHED_FIFO prio 80.
    //    Eliminates guest-internal scheduling noise so spikes isolate hypervisor/Pillar-1 contention!
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(0, &cpuset);
    if (::sched_setaffinity(0, sizeof(cpuset), &cpuset) != 0) {
        std::cerr << "WARNING: sched_setaffinity failed: " << std::strerror(errno) << '\n';
    }

    sched_param sp{};
    sp.sched_priority = 80;
    if (::sched_setscheduler(0, SCHED_FIFO, &sp) != 0) {
        std::cerr << "WARNING: sched_setscheduler(SCHED_FIFO) failed: "
                  << std::strerror(errno) << '\n';
    }

    // 4. Pre-allocate & zero-fill sample buffer so zero heap allocations occur inside the hot loop.
    std::vector<int64_t> latencies_us(kMeasureIters, 0);

    // Snapshot minor/major page fault counters before the timed loop (expect delta == 0).
    rusage ru_before{};
    ::getrusage(RUSAGE_SELF, &ru_before);

    // 5. Absolute-time periodic sleep loop (TIMER_ABSTIME prevents cumulative drift).
    //    Wakes every 10 ms; any extra delay (`woke_ns - next_ns`) is wakeup latency from host/Domain B!
    uint64_t next_ns = now_ns() + kPeriodNs;
    uint64_t missed_deadlines = 0;

    for (std::size_t i = 0; i < kWarmupIters + kMeasureIters; ++i) {
        const timespec target = ns_to_timespec(next_ns);
        int rc = 0;
        // Retry if a signal interrupts the sleep (EINTR); abort on any real error.
        do {
            rc = ::clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &target, nullptr);
        } while (rc == EINTR);
        if (rc != 0) {
            std::cerr << "clock_nanosleep failed: " << std::strerror(rc) << '\n';
            return 1;
        }

        const uint64_t woke_ns = now_ns();
        // Wakeup latency = how late Domain A actually got CPU time past its 10 ms target.
        const int64_t lat_us = (woke_ns >= next_ns)
                                   ? static_cast<int64_t>((woke_ns - next_ns) / 1000ULL)
                                   : 0;
        if (i >= kWarmupIters) {
            latencies_us[i - kWarmupIters] = lat_us;
        }

        // If host/Domain B starved us past >1 full 10 ms period, count missed deadlines and
        // resync next_ns into the future (prevents a catch-up storm fabricating fake spikes).
        next_ns += kPeriodNs;
        if (woke_ns >= next_ns) {
            const uint64_t missed = (woke_ns - next_ns) / kPeriodNs + 1;
            if (i >= kWarmupIters) {
                missed_deadlines += missed;
            }
            next_ns += missed * kPeriodNs;
        }
    }

    rusage ru_after{};
    ::getrusage(RUSAGE_SELF, &ru_after);

    std::sort(latencies_us.begin(), latencies_us.end());
    std::cout << "samples=" << latencies_us.size()
              << " min_us=" << latencies_us.front()
              << " p50_us=" << percentile(latencies_us, 0.50)
              << " p99_us=" << percentile(latencies_us, 0.99)
              << " p99.9_us=" << percentile(latencies_us, 0.999)
              << " max_us=" << latencies_us.back()
              << " missed_deadlines=" << missed_deadlines
              << " minflt_delta=" << (ru_after.ru_minflt - ru_before.ru_minflt)
              << " majflt_delta=" << (ru_after.ru_majflt - ru_before.ru_majflt)
              << '\n';
    return 0;
}
