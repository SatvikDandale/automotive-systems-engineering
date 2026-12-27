// Gate 1.2 Challenge — Deliberately Flawed Real-Time Latency Benchmark!
// DO NOT USE THIS AS A TEMPLATE!
// Read this code and list AT LEAST 3 bugs that invalidate its latency measurements.

#include <chrono>
#include <ctime>
#include <fcntl.h>
#include <iostream>
#include <unistd.h>
#include <vector>

#include "mock_sensor_uapi.h"

int main() {
    const int fd = ::open("/dev/mock_sensor", O_RDONLY);
    std::vector<double> latencies_us;

    for (int i = 0; i < 200; ++i) {
        mock_sample s{};
        ::read(fd, &s, sizeof(s));

        timespec now{};
        ::clock_gettime(CLOCK_REALTIME, &now);
        uint64_t now_ns = static_cast<uint64_t>(now.tv_sec) * 1'000'000'000ULL +
                          static_cast<uint64_t>(now.tv_nsec);

        double lat = static_cast<double>(now_ns - s.ktime_ns) / 1000.0;
        latencies_us.push_back(lat);

        std::cout << "sample " << i << " latency=" << lat << " us\n";
    }

    double sum = 0.0;
    for (double x : latencies_us) sum += x;
    std::cout << "Average latency: " << (sum / static_cast<double>(latencies_us.size())) << " us\n";
    ::close(fd);
    return 0;
}
