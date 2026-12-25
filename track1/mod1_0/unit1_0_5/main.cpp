#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>

// Simulated ARM PL011 UART MMIO register block (subset of real hardware offsets).
// On real ARM64 silicon, these addresses live in peripheral physical space (e.g., 0x09000000
// on QEMU virt) and are accessed via volatile / kernel readl() & writel().
struct Pl011Regs {
    volatile uint32_t DR;   // 0x00: Data Register (TX/RX byte in bits [7:0])
    uint32_t reserved0[5];  // 0x04..0x14
    volatile uint32_t FR;   // 0x18: Flag Register (read-only status bits)
    uint32_t reserved1[5];  // 0x1C..0x2C
    volatile uint32_t CR;   // 0x30: Control Register (read-modify-write)
    uint32_t reserved2[4];  // 0x34..0x40
    volatile uint32_t ICR;  // 0x44: Interrupt Clear Register (Write-1-to-Clear / W1C)
};

// Always verify MMIO struct offsets at compile time!
static_assert(offsetof(Pl011Regs, FR) == 0x18, "PL011 FR offset mismatch");
static_assert(offsetof(Pl011Regs, CR) == 0x30, "PL011 CR offset mismatch");
static_assert(offsetof(Pl011Regs, ICR) == 0x44, "PL011 ICR offset mismatch");

// Bitmask constants from the ARM PrimeCell PL011 Technical Reference Manual:
constexpr uint32_t kFrTxff = (1U << 5U);  // Bit 5: TX FIFO Full
constexpr uint32_t kFrRxfe = (1U << 4U);  // Bit 4: RX FIFO Empty
constexpr uint32_t kFrBusy = (1U << 3U);  // Bit 3: UART Busy

constexpr uint32_t kCrUartEn = (1U << 0U); // Bit 0: UART Enable
constexpr uint32_t kCrTxEn   = (1U << 8U); // Bit 8: Transmit Enable
constexpr uint32_t kCrRxEn   = (1U << 9U); // Bit 9: Receive Enable

constexpr uint32_t kIcrRxIc  = (1U << 4U); // Bit 4: Clear RX Interrupt (W1C)

// Safe MMIO-style helpers
uint32_t mmio_read32(const volatile uint32_t& reg) noexcept {
    return reg;
}

void mmio_write32(volatile uint32_t& reg, uint32_t val) noexcept {
    reg = val;
}

void mmio_set_bits(volatile uint32_t& reg, uint32_t mask) noexcept {
    mmio_write32(reg, mmio_read32(reg) | mask);
}

void mmio_clear_bits(volatile uint32_t& reg, uint32_t mask) noexcept {
    mmio_write32(reg, mmio_read32(reg) & ~mask);
}

void decode_flag_reg(uint32_t fr) {
    std::cout << "FR=0x" << std::hex << std::setw(8) << std::setfill('0') << fr << std::dec
              << " | TXFF=" << ((fr & kFrTxff) != 0U)
              << " RXFE=" << ((fr & kFrRxfe) != 0U)
              << " BUSY=" << ((fr & kFrBusy) != 0U) << '\n';
}

int main() {
    Pl011Regs uart{};

    // 1. Hardware reports RX FIFO empty + BUSY
    mmio_write32(uart.FR, kFrRxfe | kFrBusy);
    decode_flag_reg(mmio_read32(uart.FR));

    // 2. Read-Modify-Write on Control Register: enable UART + TX + RX, then disable TX
    mmio_set_bits(uart.CR, kCrUartEn | kCrTxEn | kCrRxEn);
    std::cout << "CR after enable = 0x" << std::hex << mmio_read32(uart.CR) << std::dec << '\n';

    mmio_clear_bits(uart.CR, kCrTxEn);
    std::cout << "CR after TX off = 0x" << std::hex << mmio_read32(uart.CR) << std::dec << '\n';

    // 3. Write-1-to-Clear (W1C): NEVER do read-modify-write on W1C registers!
    // Write ONLY the bit you intend to clear.
    mmio_write32(uart.ICR, kIcrRxIc);
    std::cout << "ICR wrote W1C   = 0x" << std::hex << mmio_read32(uart.ICR) << std::dec << '\n';

    return 0;
}
