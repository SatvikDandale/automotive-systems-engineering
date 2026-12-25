#include <cstdint>
#include <cstdio>
#include <iostream>
#include <unistd.h>

// 1. These three globals land in DIFFERENT ELF sections:
constexpr const char* kBanner = "AUTO-ELF-LAB"; // .rodata (read-only)
int32_t g_init_val = 42;                        // .data (initialized writable)
int32_t g_zero_val = 0;                         // .bss  (zero-init, takes 0 bytes in file!)

// 2. C++ overloaded functions -> name-mangled in the symbol table!
int32_t scale_reading(int32_t v) {
    return v * 2;
}

int32_t scale_reading(int32_t v, int32_t offset) {
    return (v * 2) + offset;
}

// 3. C linkage -> NOT name-mangled (how C++ talks to C/kernel/QNX libs)
extern "C" int32_t c_abi_add(int32_t a, int32_t b) {
    return a + b;
}

// Small helper we will step into with gdb (and optionally crash!)
void process_sensor(int32_t* ptr) {
    const int32_t scaled = scale_reading(*ptr, g_init_val);
    g_zero_val = c_abi_add(scaled, 1);
    std::cout << kBanner << " result=" << g_zero_val << '\n';
}

int main() {
    std::cout << "pid=" << ::getpid() << '\n';

    int32_t reading = 10;
    process_sensor(&reading);

    // === CRASH INJECTION FOR GDB (uncomment for Step D) ===
    // int32_t* bad_ptr = nullptr;
    // process_sensor(bad_ptr); // SIGSEGV inside process_sensor!

    return 0;
}
