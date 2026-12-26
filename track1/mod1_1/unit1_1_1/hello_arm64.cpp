#include <array>
#include <iostream>
#include <sys/utsname.h>

int main() {
    utsname u{};
    if (::uname(&u) != 0) {
        std::cerr << "uname failed\n";
        return 1;
    }

    constexpr std::array<int, 4> kValues{10, 20, 30, 40};
    int sum = 0;
    for (int v : kValues) {
        sum += v;
    }

    std::cout << "OS=" << u.sysname << " release=" << u.release
              << " machine=" << u.machine << '\n';
    std::cout << "sum=" << sum << '\n';
    return 0;
}
