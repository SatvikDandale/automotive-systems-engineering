#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <sys/mman.h>
#include <sys/resource.h>
#include <unistd.h>

// --- Part 1: Struct Padding & Layout ---
// Ordering fields carelessly wastes bytes due to CPU alignment rules.
struct BadLayout {
    uint8_t a;  // 1 byte + 7 bytes padding!
    uint64_t b; // 8 bytes (must sit on 8-byte boundary)
    uint8_t c;  // 1 byte + 7 bytes trailing padding!
};

struct GoodLayout {
    uint64_t b; // 8 bytes
    uint8_t a;  // 1 byte
    uint8_t c;  // 1 byte + 6 bytes padding
};

struct Faults {
    long minor{};
    long major{};
};

Faults get_faults() {
    rusage u{};
    ::getrusage(RUSAGE_SELF, &u);
    return {u.ru_minflt, u.ru_majflt};
}

// Touch one byte per 4 KB page so the OS must fault every page in.
// volatile prevents -O2 from dead-store-eliminating writes to memory we don't read back!
void touch_pages(uint8_t* data, std::size_t bytes) {
    constexpr std::size_t kPage = 4096;
    volatile uint8_t* vdata = data;
    for (std::size_t i = 0; i < bytes; i += kPage) {
        vdata[i] = static_cast<uint8_t>(((i / kPage) + 1U) & 0xFFU);
    }
}

// --- Part 2: Safe Major Page Fault Probe (No OOM Risk) ---
void probe_major_fault() {
    constexpr std::size_t kBytes = 4U * 1024U * 1024U; // 4 MB
    const char* path = "./majflt_probe.bin";

    int fd = ::open(path, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd < 0 || ::ftruncate(fd, static_cast<off_t>(kBytes)) != 0) {
        std::cerr << "file setup failed: " << std::strerror(errno) << '\n';
        return;
    }

    void* map = ::mmap(nullptr, kBytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (map == MAP_FAILED) {
        ::close(fd);
        return;
    }

    // Populate pages, flush to disk, unmap PTEs, THEN evict from page cache.
    // (POSIX_FADV_DONTNEED won't drop pages that are still actively mapped!)
    auto* bytes = static_cast<uint8_t*>(map);
    touch_pages(bytes, kBytes);
    ::msync(map, kBytes, MS_SYNC);
    ::munmap(map, kBytes);
    ::posix_fadvise(fd, 0, static_cast<off_t>(kBytes), POSIX_FADV_DONTNEED);

    map = ::mmap(nullptr, kBytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (map == MAP_FAILED) {
        ::close(fd);
        return;
    }
    bytes = static_cast<uint8_t*>(map);

    const Faults before = get_faults();
    const auto t0 = std::chrono::steady_clock::now();
    volatile uint8_t sink = 0;
    for (std::size_t i = 0; i < kBytes; i += 4096) {
        sink = static_cast<uint8_t>(sink + bytes[i]);
    }
    const auto t1 = std::chrono::steady_clock::now();
    const Faults after = get_faults();

    const auto us = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
    std::cout << "[Major Fault Probe] minflt=" << (after.minor - before.minor)
              << " majflt=" << (after.major - before.major)
              << " time=" << us << " us\n";

    ::munmap(map, kBytes);
    ::close(fd);
    ::unlink(path);
}

int main(int argc, char** argv) {
    // 1. Struct layout comparison
    std::cout << "sizeof(BadLayout)=" << sizeof(BadLayout)
              << " (offset b=" << offsetof(BadLayout, b) << ")\n";
    std::cout << "sizeof(GoodLayout)=" << sizeof(GoodLayout)
              << " (offset a=" << offsetof(GoodLayout, a) << ")\n";

    // Optional --lock flag enables mlockall() (needs sudo if RLIMIT_MEMLOCK is low).
    const bool use_mlock = (argc > 1 && std::strcmp(argv[1], "--lock") == 0);
    if (use_mlock) {
        if (::mlockall(MCL_CURRENT | MCL_FUTURE) != 0) {
            std::cerr << "mlockall failed (" << std::strerror(errno)
                      << "). Try running with sudo!\n";
            return 1;
        }
        std::cout << "[mlockall] ACTIVE\n";
    }

    // 2. Minor page faults: use lazy anonymous mmap (NOT std::vector, which zero-fills
    //    every byte inside its constructor and faults all pages BEFORE Pass 1!).
    constexpr std::size_t kBufSize = 16U * 1024U * 1024U; // 16 MB
    void* raw = ::mmap(nullptr, kBufSize, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (raw == MAP_FAILED) {
        std::cerr << "mmap failed: " << std::strerror(errno) << '\n';
        return 1;
    }
    auto* buf = static_cast<uint8_t*>(raw);

    const Faults f0 = get_faults();
    touch_pages(buf, kBufSize);
    const Faults f1 = get_faults();
    touch_pages(buf, kBufSize);
    const Faults f2 = get_faults();

    std::cout << "[Pass 1] minflt=" << (f1.minor - f0.minor) << '\n';
    std::cout << "[Pass 2] minflt=" << (f2.minor - f1.minor) << '\n';

    ::munmap(raw, kBufSize);

    // 3. Major page fault probe (only run unlocked so mlockall doesn't interfere)
    if (!use_mlock) {
        probe_major_fault();
    }

    return 0;
}
