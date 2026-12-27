// Mode 2 (Fill-in-the-Blanks): Audited C++17 SCHED_FIFO + mlockall Latency Harness (Unit 1.2.5)
// Measures delivery latency of 200 samples from /dev/mock_sensor with ZERO allocations or stdio
// inside the measurement loop. Prints CSV to stdout only AFTER all 200 samples finish.

#include <array>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <iostream>
#include <sched.h>
#include <sys/mman.h>
#include <unistd.h>

#include "mock_sensor_uapi.h"

namespace {

constexpr std::size_t kSamples = 200;
constexpr int kTargetCpu = 1;
constexpr int kRtPrio = 80;

struct SampleRecord {
    uint32_t seq;
    int64_t latency_us;
    uint32_t overruns;
};

[[nodiscard]] uint64_t monotonic_now_ns() noexcept {
    timespec ts{};
    ::clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * 1'000'000'000ULL +
           static_cast<uint64_t>(ts.tv_nsec);
}

void prefault_stack() noexcept {
    volatile unsigned char dummy[16 * 1024];
    for (std::size_t i = 0; i < sizeof(dummy); i += 4096) {
        dummy[i] = 0;
    }
}

} // namespace

int main() {
    // 1. Verify CLOCK_MONOTONIC resolution before trusting any timestamp
    timespec res{};
    if (::clock_getres(CLOCK_MONOTONIC, &res) != 0) {
        std::cerr << "clock_getres failed: " << std::strerror(errno) << '\n';
        return 1;
    }
    std::cerr << "# CLOCK_MONOTONIC resolution: " << res.tv_nsec << " ns\n";

    // TODO 1: Pin this process to CPU `kTargetCpu` using cpu_set_t, CPU_ZERO, CPU_SET,
    //         and sched_setaffinity(0, sizeof(cpus), &cpus). Check for error (< 0)!
    /* TODO */

    // TODO 2: Switch to real-time SCHED_FIFO with priority `kRtPrio` using
    //         sched_param sp{}; sp.sched_priority = kRtPrio;
    //         and sched_setscheduler(0, SCHED_FIFO, &sp). Check for error (< 0)!
    /* TODO */

    // TODO 3: Lock all current and future memory pages in RAM using
    //         mlockall(MCL_CURRENT | MCL_FUTURE). Check for error (< 0)!
    /* TODO */

    // Pre-allocate and pre-fault stack buffers BEFORE entering hot loop
    std::array<SampleRecord, kSamples> records{};
    records.fill(SampleRecord{0, 0, 0});
    prefault_stack();

    const int fd = ::open("/dev/mock_sensor", O_RDWR);
    if (fd < 0) {
        std::cerr << "open(/dev/mock_sensor) failed: " << std::strerror(errno) << '\n';
        return 1;
    }

    // Flush any stale unread samples sitting in the ring before measurement starts
    if (::ioctl(fd, MOCK_SENSOR_IOC_RESET) < 0) {
        std::cerr << "ioctl(RESET) failed: " << std::strerror(errno) << '\n';
        ::close(fd);
        return 1;
    }

    // ==================== TIMED HOT LOOP (ZERO STDIO / ZERO ALLOC) ====================
    for (std::size_t i = 0; i < kSamples; ++i) {
        mock_sample sample{};
        const ssize_t n = ::read(fd, &sample, sizeof(sample));
        const uint64_t now_ns = monotonic_now_ns();
        if (n != static_cast<ssize_t>(sizeof(sample))) {
            ::close(fd);
            std::cerr << "read failed at sample " << i << '\n';
            return 1;
        }
        const int64_t delta_ns =
            static_cast<int64_t>(now_ns) - static_cast<int64_t>(sample.ktime_ns);
        records[i] = SampleRecord{sample.seq, delta_ns / 1000, sample.overruns};
    }
    // ==================================================================================

    ::close(fd);

    // Emit CSV only AFTER measurement finishes
    std::cout << "idx,seq,latency_us,overruns\n";
    for (std::size_t i = 0; i < kSamples; ++i) {
        std::cout << i << ','
                  << records[i].seq << ','
                  << records[i].latency_us << ','
                  << records[i].overruns << '\n';
    }
    return 0;
}
