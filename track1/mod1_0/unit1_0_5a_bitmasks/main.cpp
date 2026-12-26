#include <bitset>
#include <cstdint>
#include <iostream>

// Named single-bit masks using 1U << N (always unsigned!)
constexpr uint8_t kBitEnable = (1U << 0U); // 0b0000'0001 (0x01)
constexpr uint8_t kBitReady  = (1U << 3U); // 0b0000'1000 (0x08)
constexpr uint8_t kBitError  = (1U << 7U); // 0b1000'0000 (0x80)

void print_reg(const char* label, uint8_t val) {
    std::cout << label << ": bin=" << std::bitset<8>(val)
              << " hex=0x" << std::hex << static_cast<unsigned>(val) << std::dec << '\n';
}

// Mode 2 (TODO): extract `width` bits starting at bit position `lsb`.
// Example: reg=0b0110'0000, lsb=5, width=2 -> returns 3 (0b11).
constexpr uint8_t extract_field(uint8_t reg, uint8_t lsb, uint8_t width) noexcept {
    const uint32_t mask = /* TODO: create a mask with `width` 1-bits */;
    return static_cast<uint8_t>(/* TODO: shift reg right by lsb, then AND with mask */);
}

int main() {
    uint8_t reg = 0U;
    print_reg("start       ", reg);

    // 1. Set bits with OR (|=)
    reg |= kBitEnable;
    reg |= kBitReady;
    print_reg("set EN+RDY  ", reg);

    // 2. Test a single bit with AND (&)
    std::cout << "is READY?   : " << ((reg & kBitReady) != 0U) << '\n';
    std::cout << "is ERROR?   : " << ((reg & kBitError) != 0U) << '\n';

    // 3. Clear a single bit with AND + NOT (&= ~)
    reg &= static_cast<uint8_t>(~kBitReady);
    print_reg("clear RDY   ", reg);

    // 4. Multi-bit field: write 0b11 (3) into bits [6:5]
    constexpr uint8_t kFieldLsb = 5U;
    constexpr uint32_t kFieldMask = 0x3U; // uint32_t avoids C++ signed-int promotion on ~!
    reg = static_cast<uint8_t>((static_cast<uint32_t>(reg) & ~(kFieldMask << kFieldLsb)) |
                               (3U << kFieldLsb));
    print_reg("set [6:5]=3 ", reg);

    std::cout << "read [6:5]  : "
              << static_cast<unsigned>(extract_field(reg, kFieldLsb, 2U)) << '\n';

    return 0;
}
