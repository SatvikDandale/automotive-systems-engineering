// Low-priority noisy-neighbor helper (Units 1.2.3 - 1.2.5)
// Usage:
//   ./hazard_trigger --spinlock [--count N]   (default N=30 -> ~1.7 s; use N=90 -> ~5.2 s for 1.2.5)
//   ./hazard_trigger --safe     [--count N]

#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <string_view>
#include <thread>
#include <unistd.h>

#include "mock_sensor_uapi.h"

int main(int argc, char** argv) {
    unsigned long cmd = MOCK_SENSOR_IOC_SPINLOCK_HAZARD;
    int count = 30;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--safe") {
            cmd = MOCK_SENSOR_IOC_SAFE_WORK;
        } else if (arg == "--spinlock") {
            cmd = MOCK_SENSOR_IOC_SPINLOCK_HAZARD;
        } else if (arg == "--count" && i + 1 < argc) {
            count = std::atoi(argv[++i]);
            if (count <= 0) {
                std::cerr << "--count must be > 0\n";
                return 1;
            }
        } else {
            std::cerr << "Usage: " << argv[0] << " [--spinlock | --safe] [--count N]\n";
            return 1;
        }
    }

    const int fd = ::open("/dev/mock_sensor", O_RDWR);
    if (fd < 0) {
        std::cerr << "open(/dev/mock_sensor) failed: " << std::strerror(errno) << '\n';
        return 1;
    }

    for (int i = 0; i < count; ++i) {
        if (::ioctl(fd, cmd) < 0) {
            std::cerr << "ioctl failed: " << std::strerror(errno) << '\n';
            ::close(fd);
            return 1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    ::close(fd);
    return 0;
}
