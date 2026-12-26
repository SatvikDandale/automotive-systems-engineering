# Unit 1.0.5 — ARMv8-A & Automotive SoC Hardware Literacy (+ PL011 Code Read)

> **Track:** Track 1 · **Module:** 1.0 (Foundations Bridge)
> **Goal:** Build the silicon mental model required for bootloaders, Linux drivers, and hypervisors (EL0–EL3, MMU/SMMU, GICv3, DMA, MMIO), practice bitfield/MMIO register manipulation, and read real Linux driver code via Bootlin Elixir.
> **Files in this directory:**
> - [CMakeLists.txt](./CMakeLists.txt) — Strict C++17 build
> - [main.cpp](./main.cpp) — Mode 1 (Guided Hand-Type): PL011 UART MMIO register-map simulator

---

## 1. Mental Model & Theory

### 1.1 ARMv8-A Exception Levels (Privilege Rings)
- **EL0:** Unprivileged userspace applications.
- **EL1:** OS kernel (Linux, QNX Neutrino).
- **EL2:** Type-1 Hypervisor (QNX Hypervisor, Xen, KVM) controlling Stage-2 memory & virtual IRQs.
- **EL3:** Secure Monitor / ARM Trusted Firmware (TF-A) — highest privilege, owns Secure Boot & PSCI power states.

*(Higher number = higher privilege. A bug in EL0 crashes one app; a bug in EL1 panics the OS; a bug in EL2 breaks isolation across all VMs.)*

### 1.2 Two-Stage Address Translation & SMMU
- Inside a VM, the **CPU MMU hardware** walks two sets of page tables:
  - **Stage-1** (configured by the guest OS at EL1): `VA → IPA` (Virtual Address → Intermediate Physical Address).
  - **Stage-2** (configured by the hypervisor at EL2): `IPA → PA` (real RAM). A guest OS cannot even *name* another VM's physical RAM.
- **Critical catch:** Peripherals doing **DMA** (Direct Memory Access) write directly to physical RAM, **bypassing the CPU's MMU!** An **SMMU (System MMU / IOMMU)** sits between peripherals and RAM to translate/restrict DMA addresses—without it, a compromised QM guest can program a DMA engine to overwrite an ASIL guest's memory.

### 1.3 GICv3 / vGIC
Generic Interrupt Controller routing hardware IRQs (SPIs = shared peripheral interrupts, PPIs = per-CPU private interrupts, SGIs = software-generated IPIs) to specific CPU cores, and letting EL2 inject virtual interrupts into guest VMs.

### 1.4 MMIO, `volatile`, and ARMv8 Barriers
- Hardware device registers are mapped into physical address space (**MMIO**). Reading/writing them has hardware side effects (e.g., popping a FIFO or clearing an IRQ).
- **`volatile`** stops the *compiler* from caching, merging, or deleting a register access—**NOT** the CPU from reordering! For thread safety you need `std::atomic`; for hardware/device ordering you need CPU barriers (wrapped by Linux's `readl()`/`writel()`, which emit appropriate `dmb`-based ordering barriers on ARM64):
  - **`dmb <domain><type>` (Data Memory Barrier):** Guarantees *visibility order* for **explicit memory accesses** (e.g., `dmb ish` across CPU cores, `dmb oshst` for stores visible to peripherals/DMA). It does **not** stall unrelated instructions or wait for prior accesses to finish.
  - **`dsb <domain><type>` (Data Synchronization Barrier):** Stronger than `dmb`—halts **all** subsequent instructions until prior memory accesses, **cache maintenance**, and **TLB maintenance** ops in the specified domain have *completed*. *(Used after `tlbi`/cache flushes, and for Linux's `wmb()`/`mb()` on ARM64.)*
  - **`isb` (Instruction Synchronization Barrier):** Flushes the CPU pipeline and refetches subsequent instructions so changes to **system registers** (e.g., enabling the MMU in `SCTLR_EL1` or switching `TTBR0_EL1`) take effect for the instructions that follow. Usually paired *after* `dsb` (`dsb sy; isb`), because `isb` alone doesn't wait for prior data/TLB ops to finish.

*(Quick rule of thumb: `dmb` = order data between observers; `dsb` = wait until data/cache/TLB ops finish; `isb` = make system-register changes take effect in the instruction pipeline.)*

### 1.5 Data Structures & Bit Mechanics Used in `main.cpp`
Before hand-typing [main.cpp](./main.cpp), make sure these 4 idioms feel familiar:
1. **Register-Map Struct (`Pl011Regs`):** A `struct` mirroring a hardware peripheral's byte offsets. `uint32_t reserved0[5];` skips unused offsets (5 × 4 = 20 bytes) so `FR` lands exactly at `0x18`. Always guard with `static_assert(offsetof(...))`.
2. **Bitmasks (`1U << N`):** A single 32-bit register packs up to 32 independent boolean flags. `(1U << 5U)` creates a mask with only bit 5 set (`0b100000` = `0x20`).
   - *Read flag:* `(reg & mask) != 0U`
   - *Set bit (Read-Modify-Write):* `reg = reg | mask`
   - *Clear bit (Read-Modify-Write):* `reg = reg & ~mask`
3. **W1C (Write-1-to-Clear):** Special interrupt-clear registers where writing a `1` clears that pending interrupt and writing `0` leaves it alone. **Never** use read-modify-write on a W1C register—write *only* the bit(s) you want to clear (`mmio_write32(uart.ICR, kIcrRxIc)`).
   - *Real-hardware note:* On real PL011 silicon, `ICR` is **write-only** (reading it returns 0/undefined; our simulator reads `uart.ICR` back purely to verify the written bit in RAM).

### 1.6 Board Buses (Breadth Only — No PCB Physics)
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
