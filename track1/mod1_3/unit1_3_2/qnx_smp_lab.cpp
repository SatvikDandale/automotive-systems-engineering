// Mode 1 (Guided Hand-Type): QNX Neutrino 8.0 POSIX SMP & CPU Pinning Lab (Unit 1.3.2)
// Spawns a SCHED_FIFO Producer (CPU 1, prio 60) and Consumer (CPU 2, prio 62)
// communicating over a bounded ring buffer protected by std::mutex + std::condition_variable.
//
// Build (WSL2 after `source ~/qnx800/qnxsdp-env.sh`):
//   q++ -Vgcc_ntox86_64_cxx -std=c++17 -D_QNX_SOURCE -Wall -Wextra -Wconversion -Werror -O2 \
//       qnx_smp_lab.cpp -o qnx_smp_lab

#include <array>
#include <cerrno>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <time.h> // POSIX clock_gettime, CLOCK_MONOTONIC, nanosleep (strictly required on QNX vs <ctime>)
#include <iostream>
#include <mutex>
#include <pthread.h>
#include <sched.h>
#include <sys/neutrino.h>
#include <unistd.h>

namespace {

constexpr std::size_t kCap = 16;
constexpr std::size_t kMask = kCap - 1;
constexpr uint32_t kTotalItems = 250; // ~2.5 s run at 10 ms period so `pidin threads` can catch it

struct Msg {
    uint32_t seq;
    uint64_t send_ns;
};

uint64_t monotonic_now_ns() noexcept {
    timespec ts{};
    ::clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * 1'000'000'000ULL +
           static_cast<uint64_t>(ts.tv_nsec);
}

// QNX CPU pinning: bitmask where bit N = CPU N (unlike Linux sched_setaffinity)
void pin_to_cpu(int cpu, const char* name) {
    const unsigned mask = 1U << static_cast<unsigned>(cpu);
    if (ThreadCtl(_NTO_TCTL_RUNMASK, reinterpret_cast<void*>(static_cast<uintptr_t>(mask))) == -1) {
        std::cerr << name << ": ThreadCtl(RUNMASK) failed: " << std::strerror(errno) << '\n';
    }
}

void set_fifo_prio(int prio, const char* name) {
    sched_param sp{};
    sp.sched_priority = prio;
    const int rc = ::pthread_setschedparam(::pthread_self(), SCHED_FIFO, &sp);
    if (rc != 0) {
        std::cerr << name << ": pthread_setschedparam(" << prio
                  << ") failed: " << std::strerror(rc) << '\n';
    }
}

struct SharedState {
    std::mutex mtx;
    std::condition_variable cv_not_empty;
    std::condition_variable cv_not_full;
    std::array<Msg, kCap> ring{};
    std::size_t head = 0;
    std::size_t tail = 0;
    std::size_t count = 0;
    bool done = false;
};

void* producer_fn(void* arg) {
    auto* st = static_cast<SharedState*>(arg);
    pin_to_cpu(1, "producer");
    set_fifo_prio(60, "producer");

    for (uint32_t i = 0; i < kTotalItems; ++i) {
        const timespec sleep_req{0, 10'000'000L}; // 10 ms period
        ::nanosleep(&sleep_req, nullptr);

        {
            std::unique_lock<std::mutex> lk(st->mtx);
            st->cv_not_full.wait(lk, [st] { return st->count < kCap; });
            st->ring[st->head] = Msg{i, monotonic_now_ns()};
            st->head = (st->head + 1) & kMask;
            ++st->count;
        }
        st->cv_not_empty.notify_one();
    }

    {
        std::lock_guard<std::mutex> lk(st->mtx);
        st->done = true;
    }
    st->cv_not_empty.notify_one();
    return nullptr;
}

void* consumer_fn(void* arg) {
    auto* st = static_cast<SharedState*>(arg);
    pin_to_cpu(2, "consumer");
    set_fifo_prio(62, "consumer");

    int64_t min_us = INT64_MAX;
    int64_t max_us = 0;
    int64_t sum_us = 0;
    uint32_t rx = 0;

    for (;;) {
        Msg m{};
        {
            std::unique_lock<std::mutex> lk(st->mtx);
            st->cv_not_empty.wait(lk, [st] { return st->count > 0 || st->done; });
            if (st->count == 0 && st->done) {
                break;
            }
            m = st->ring[st->tail];
            st->tail = (st->tail + 1) & kMask;
            --st->count;
        }
        st->cv_not_full.notify_one();

        const int64_t delta_us =
            static_cast<int64_t>(monotonic_now_ns() - m.send_ns) / 1000;
        if (delta_us < min_us) min_us = delta_us;
        if (delta_us > max_us) max_us = delta_us;
        sum_us += delta_us;
        ++rx;
    }

    std::cout << "received=" << rx
              << " min_us=" << min_us
              << " avg_us=" << (rx ? (sum_us / rx) : 0)
              << " max_us=" << max_us << '\n';
    return nullptr;
}

} // namespace

int main() {
    SharedState state{};
    pthread_t prod{};
    pthread_t cons{};

    std::cout << "Starting QNX SMP lab (producer=CPU1 prio60, consumer=CPU2 prio62)...\n";
    if (::pthread_create(&cons, nullptr, consumer_fn, &state) != 0 ||
        ::pthread_create(&prod, nullptr, producer_fn, &state) != 0) {
        std::cerr << "pthread_create failed\n";
        return 1;
    }

    ::pthread_join(prod, nullptr);
    ::pthread_join(cons, nullptr);
    return 0;
}
