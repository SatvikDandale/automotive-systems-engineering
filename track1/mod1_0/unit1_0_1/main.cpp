#include <array>
#include <cstdint>
#include <fcntl.h>
#include <iostream>
#include <memory>
#include <unistd.h>

enum class SensorId : uint8_t {
    WheelSpeed = 0x01,
    BrakePressure = 0x02,
};

constexpr std::size_t kFrameSize = 4;

// Minimal RAII wrapper for a POSIX file descriptor.
class ScopedFd {
public:
    explicit ScopedFd(int fd) noexcept : fd_(fd) {}

    ~ScopedFd() noexcept {
        if (fd_ >= 0) {
            static_cast<void>(::close(fd_));
            std::cout << "[ScopedFd] closed fd=" << fd_ << '\n';
        }
    }

    // Prevent accidental double-close by forbidding copy.
    // ScopedFd(const ScopedFd&) = delete;
    // ScopedFd& operator=(const ScopedFd&) = delete;

    // Allow explicit ownership transfer (move).
    ScopedFd(ScopedFd&& other) noexcept : fd_(other.fd_) {
        other.fd_ = -1;
    }

    ScopedFd& operator=(ScopedFd&& other) noexcept {
        if (this != &other) {
            if (fd_ >= 0) {
                static_cast<void>(::close(fd_));
            }
            fd_ = other.fd_;
            other.fd_ = -1;
        }
        return *this;
    }

    [[nodiscard]] int get() const noexcept { return fd_; }
    [[nodiscard]] bool valid() const noexcept { return fd_ >= 0; }

private:
    int fd_;
};

struct SensorFrame {
    SensorId id{};
    uint16_t raw_value{};
    uint8_t status{};
};

// Big-endian 4-byte frame parser using a fixed-size stack array (zero heap alloc).
[[nodiscard]] bool parse_frame(const std::array<uint8_t, kFrameSize>& bytes,
                               SensorFrame& out) noexcept {
    switch (bytes[0]) {
        case static_cast<uint8_t>(SensorId::WheelSpeed):
            out.id = SensorId::WheelSpeed;
            break;
        case static_cast<uint8_t>(SensorId::BrakePressure):
            out.id = SensorId::BrakePressure;
            break;
        default:
            return false;
    }
    const auto hi = static_cast<uint32_t>(bytes[1]);
    const auto lo = static_cast<uint32_t>(bytes[2]);
    out.raw_value = static_cast<uint16_t>((hi << 8U) | lo);
    out.status = bytes[3];
    return true;
}

int main(int argc, char** /*argv*/) {
    // 1. RAII + Move ownership check
    ScopedFd fd1{::open("/dev/zero", O_RDONLY)};
    if (!fd1.valid()) {
        std::cerr << "open failed\n";
        return 1;
    }
    std::cout << "fd1=" << fd1.get() << '\n';

    ScopedFd fd2 = std::move(fd1); // ownership transfers; fd1 becomes -1
    std::cout << "after move: fd1=" << fd1.get() << ", fd2=" << fd2.get() << '\n';

    // 2. Fixed-size stack buffer parsing (no heap allocation)
    const std::array<uint8_t, kFrameSize> raw{0x01, 0x02, 0x58, 0x00};
    SensorFrame frame{};
    if (parse_frame(raw, frame)) {
        std::cout << "parsed id=" << static_cast<unsigned>(frame.id)
                  << " raw_value=" << frame.raw_value
                  << " status=" << static_cast<unsigned>(frame.status) << '\n';
    }

    // 3. Single-owner heap object (freed automatically at end of scope)
    auto scratch = std::make_unique<int>(argc);
    std::cout << "scratch=" << *scratch << '\n';

    // === FAULT INJECTION ZONE (uncomment ONE at a time, rebuild, run) ===
    //
    // Bug 1 — Implicit narrowing conversion (caught at COMPILE TIME by -Wconversion -Werror):
    // const uint8_t truncated = frame.raw_value; // 0x0258 = 600 -> wraps to 88
    // std::cout << "truncated=" << static_cast<unsigned>(truncated) << '\n';
    //
    // Bug 2 — Signed integer overflow (caught at RUNTIME by UBSan):
    // int32_t counter = 2147483647; // INT32_MAX
    // counter += argc;              // argc=1 prevents compile-time constant folding
    // std::cout << "counter=" << counter << '\n';
    //
    // Bug 3 — Use-after-free (caught at RUNTIME by ASan):
    // int* dangling = nullptr;
    // {
    //     auto owner = std::make_unique<int>(42);
    //     dangling = owner.get(); // non-owning raw pointer borrows heap address
    // } // ~unique_ptr() frees heap memory right here
    // std::cout << "stale=" << *dangling << '\n';

    return 0;
}
