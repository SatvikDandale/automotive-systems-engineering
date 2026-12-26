#include <atomic>
#include <chrono>
#include <cstring>
#include <iostream>
#include <thread>

// Minimal automotive-style daemon for Unit 1.1.3 (overlay auto-start + gdbserver lab).
// Normal mode: prints a heartbeat every 5 seconds.
// --hang mode: deliberately stalls two worker threads waiting on each other's atomic
//              flags (circular wait!) so gdbserver `thread apply all bt` pinpoints both lines.

int run_hang_bug() {
    std::atomic<bool> ready_a{false};
    std::atomic<bool> ready_b{false};

    std::thread worker_a([&] {
        // Worker A waits for B before setting ready_a -> circular deadlock!
        while (!ready_b.load(std::memory_order_acquire)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        /* TODO: store true into ready_a using memory_order_release */
    });

    std::thread worker_b([&] {
        // Worker B waits for A before setting ready_b -> circular deadlock!
        while (/* TODO: wait until ready_a.load(std::memory_order_acquire) is true */) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        ready_b.store(true, std::memory_order_release);
    });

    worker_a.join();
    worker_b.join();
    return 0;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--hang") == 0) {
        std::cout << "[mockd] entering deliberate --hang deadlock...\n" << std::flush;
        return run_hang_bug();
    }

    std::cout << "[mockd] started (heartbeat mode)\n" << std::flush;
    for (int tick = 1;; ++tick) {
        std::cout << "[mockd] heartbeat #" << tick << '\n' << std::flush;
        std::this_thread::sleep_for(std::chrono::seconds(5));
    }
}
