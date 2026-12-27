// Mode 1 (Guided Hand-Type): C++17 std::mutex + std::lock_guard Warm-Up (Unit 1.2.3)
// Closes the Unit 1.0.4 deferral: protecting a non-atomic read-modify-write critical section.

#include <cstdint>
#include <iostream>
#include <mutex>
#include <thread>

struct SharedAccount {
    std::mutex mtx;
    int64_t balance{0};

    void deposit(int64_t amount) {
        // RAII: locks mtx here; automatically unlocks when `lk` leaves scope
        std::lock_guard<std::mutex> lk(mtx);
        balance = balance + amount;
    }

    void withdraw(int64_t amount) {
        std::lock_guard<std::mutex> lk(mtx);
        balance = balance - amount;
    }
};

int main() {
    SharedAccount acct;
    constexpr int kIters = 100'000;

    std::thread t1([&] {
        for (int i = 0; i < kIters; ++i) {
            acct.deposit(1);
        }
    });
    std::thread t2([&] {
        for (int i = 0; i < kIters; ++i) {
            acct.withdraw(1);
        }
    });

    t1.join();
    t2.join();

    std::cout << "final balance = " << acct.balance << " (expected 0)\n";
    return (acct.balance == 0) ? 0 : 1;
}
