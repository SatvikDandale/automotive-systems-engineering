// Mode 2 (Fill-in-the-Blanks): C++17 RAII client for /dev/mock_sensor (Unit 1.2.1)
// Reuses the ScopedFd RAII idiom from Unit 1.0.1!

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <unistd.h>

#include "mock_sensor_uapi.h"

class ScopedFd {
public:
    explicit ScopedFd(int fd) noexcept : fd_(fd) {}
    ~ScopedFd() {
        if (fd_ >= 0) {
            ::close(fd_);
        }
    }
    ScopedFd(const ScopedFd&) = delete;
    ScopedFd& operator=(const ScopedFd&) = delete;

    [[nodiscard]] int get() const noexcept { return fd_; }
    [[nodiscard]] bool valid() const noexcept { return fd_ >= 0; }

private:
    int fd_;
};

int main() {
    // TODO 1: Open "/dev/mock_sensor" read-write (O_RDWR) and wrap it in ScopedFd.
    // Hint: ::open(path, flags) returns an int fd (or -1 on error)
    ScopedFd dev(/* TODO */);
    if (!dev.valid()) {
        std::cerr << "open(/dev/mock_sensor) failed: " << std::strerror(errno) << '\n';
        return 1;
    }

    auto read_once = [&]() -> bool {
        mock_reading sample{};
        // TODO 2: Call ::read() into &sample for sizeof(sample) bytes.
        // Hint: ::read(fd, buf_ptr, byte_count) — use dev.get() for the fd
        const ssize_t n = /* TODO */;
        if (n < 0) {
            std::cerr << "read failed: " << std::strerror(errno) << '\n';
            return false;
        }
        if (n != static_cast<ssize_t>(sizeof(sample))) {
            std::cerr << "short read: got " << n << " bytes\n";
            return false;
        }
        std::cout << "seq=" << sample.seq << " raw_value=" << sample.raw_value << '\n';
        return true;
    };

    std::cout << "--- Initial 3 reads (default step=10) ---\n";
    for (int i = 0; i < 3; ++i) {
        if (!read_once()) return 1;
    }

    // Update step to 25 via _IOW ioctl
    mock_u32 step = 25;
    if (::ioctl(dev.get(), MOCK_SENSOR_IOC_SET_STEP, &step) < 0) {
        std::cerr << "ioctl(SET_STEP) failed: " << std::strerror(errno) << '\n';
        return 1;
    }

    // TODO 3: Reset the driver's sequence counter using ::ioctl() with MOCK_SENSOR_IOC_RESET.
    // Hint: Unlike SET_STEP above, _IO(...) takes NO data pointer — just ::ioctl(fd, cmd)
    if (/* TODO */ < 0) {
        std::cerr << "ioctl(RESET) failed: " << std::strerror(errno) << '\n';
        return 1;
    }

    std::cout << "--- After SET_STEP(25) + RESET ---\n";
    for (int i = 0; i < 2; ++i) {
        if (!read_once()) return 1;
    }
    return 0;
}
