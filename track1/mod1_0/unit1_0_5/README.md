# Unit 1.0.5 — ARMv8-A & Automotive SoC Hardware Literacy (+ PL011 Code Read)

> **Track:** Track 1 · **Module:** 1.0 (Foundations Bridge)
> **Goal:** Build the silicon mental model required for bootloaders, Linux drivers, and hypervisors (EL0–EL3, MMU/SMMU, GICv3, DMA, MMIO), practice bitfield/MMIO register manipulation, and read real Linux driver code via Bootlin Elixir.
> **Files in this directory:**
> - [CMakeLists.txt](./CMakeLists.txt) — Strict C++17 build
> - [main.cpp](./main.cpp) — Mode 1 (Guided Hand-Type): PL011 UART MMIO register-map simulator

---

## 1. Mental Model & Theory

1. **ARMv8-A Exception Levels (Privilege Rings):**
   - **EL0:** Unprivileged userspace applications.
   - **EL1:** OS kernel (Linux, QNX Neutrino).
   - **EL2:** Type-1 Hypervisor (QNX Hypervisor, Xen, KVM) controlling Stage-2 memory & virtual IRQs.
   - **EL3:** Secure Monitor / ARM Trusted Firmware (TF-A) — highest privilege, owns Secure Boot & PSCI power states.
2. **Two-Stage Address Translation & SMMU:**
   - Inside a VM, the OS kernel (EL1) translates `VA → IPA` (Intermediate Physical Address). The Hypervisor (EL2) translates `IPA → PA` (real RAM) via **Stage-2 page tables**—so a guest OS cannot even *name* another VM's RAM.
   - **Critical catch:** Peripherals doing **DMA** (Direct Memory Access) write directly to physical RAM, **bypassing the CPU's MMU!** An **SMMU (System MMU / IOMMU)** sits between peripherals and RAM to translate/restrict DMA addresses—without it, a compromised QM guest can program a DMA engine to overwrite an ASIL guest's memory.
3. **GICv3 / vGIC:** Generic Interrupt Controller routing hardware IRQs (SPIs/PPIs/SGIs) to specific CPU cores, and letting EL2 inject virtual interrupts into guest VMs.
4. **MMIO, `volatile`, and Hardware Barriers:**
   - Hardware device registers are mapped into physical address space (**MMIO**). Reading/writing them has hardware side effects (e.g., popping a FIFO or clearing an IRQ).
   - **`volatile`** stops the *compiler* from caching or deleting a register access, **NOT** the CPU from reordering across threads! For thread safety you need `std::atomic`; for hardware ordering you need CPU barriers (`dmb`/`dsb`/`isb`, wrapped by Linux's `readl()`/`writel()`).
5. **Board Buses (Breadth Only — No PCB Physics):**
   - **UART:** Async serial console (early bootloader debug).
   - **I2C / SPI:** Low-speed sensor/PMIC/EEPROM control buses (addressed in Device Tree).
   - **eMMC / UFS:** Flash storage for bootloader & A/B rootfs.
   - **MDIO / CSI / DSI:** Ethernet PHY config / camera / display links. *(PCIe BAR/BDF/MSI-X primer lives in Unit 1.4.2.)*

---

## 2. Runnable Lab — Mode 1: Guided Hand-Type (WSL2 Ubuntu)

Create the folder, **hand-type** `CMakeLists.txt` and `main.cpp`, build, and run:
```bash
mkdir -p ~/automotive-labs/mod1_0/unit1_0_5
cd ~/automotive-labs/mod1_0/unit1_0_5
# Hand-type CMakeLists.txt and main.cpp here
cmake -S . -B build -G Ninja
cmake --build build
./build/unit1_0_5
```
**What to observe:**
- `FR=0x00000018` decodes to `TXFF=0 RXFE=1 BUSY=1`.
- `CR` transitions from `0x301` (UART + TX + RX enabled) to `0x201` (TX cleared, UART + RX untouched).
- `ICR` writes `0x10` directly without read-modify-write (why: if another interrupt bit was `1` during a read-modify-write on a W1C register, writing it back would *accidentally clear* an unhandled interrupt!).

---

## 3. Practice Exercises (Modes 2 & 3)

### Mode 2 — Fill-in-the-Blanks (`TODO`: Extract a Multi-Bit Field)
Add this helper to `main.cpp` (extracting a bitfield `[msb:lsb]`, e.g., bits `[6:5]` for word length in PL011's `LCR_H` register):
```cpp
constexpr uint32_t extract_bits(uint32_t reg, uint32_t lsb, uint32_t width) noexcept {
    const uint32_t mask = /* TODO: (1U << width) - 1U */;
    return /* TODO: shift reg right by lsb and apply mask */;
}
```
Test `extract_bits(0x60U, 5U, 2U)` — should return `3` (8-bit UART word length).

### Mode 3 — From Scratch (No Solution Shown Upfront)
Write a small function `bool can_transmit(const Pl011Regs& uart) noexcept` that returns `true` only if **both** `UARTEN` and `TXE` are set in `CR` **and** `TXFF` (TX FIFO full) is **0** in `FR`. Test both a ready and a FIFO-full state in `main()`.

---

## 4. Structured Industry Codebase Reading Drill (Bootlin Elixir)
Open **Bootlin Elixir** (`https://elixir.bootlin.com/linux/latest/source/`) and inspect:
- `include/linux/amba/serial.h` (PL011 register offsets & bitmasks)
- `pl011_read()` and `pl011_write()` in `drivers/tty/serial/amba-pl011.c`

Answer these **3 concrete trace questions**:
1. How does `pl011_read()` map a logical register enum (`REG_FR`, `REG_CR`) to an offset table and `readw_relaxed()`/`readl_relaxed()` call?
2. Why does the driver support both 16-bit (`readw_relaxed`) and 32-bit (`readl_relaxed`) register access?
3. Why does `pl011_write()` use the `*_relaxed()` accessors (omitting CPU memory barriers on every character) instead of full `writel()`, and when *must* a driver use non-relaxed `writel()` (or an explicit barrier)?

---

## 5. Module 1.0 Gate Preview (Challenge Before Module 1.1)
Before moving to Module 1.1, we will do a quick live oral/text gate covering:
1. Why `volatile` is NOT thread-safe in C++17, yet IS mandatory for MMIO.
2. Diagnosing a broken ELF/symbol/GDB case.
3. Fixing a broken lock-free SPSC queue so it passes TSan + `-Werror`.
4. Tracing how rogue peripheral DMA corrupts another OS's RAM without an SMMU.

## Answers (Code Read + Check):
1. 
2. 
3. 
