# Unit 1.1.3 — Device Tree (DTS/DTB) Hacking, Custom Package & Kernel vs. Userspace GDB

> **Track:** Track 1 · **Module:** 1.1 (Boot Chain, Device Tree & Embedded Linux Builds)
> **Status:** Pre-generated README *(exact DTS patch, daemon code & scripts will be refined when we reach this unit)*
> **Goal:** Master Device Tree syntax and runtime inspection (`/proc/device-tree`), inject a custom hardware node + `reserved-memory` region for Module 1.2, package a C++17 daemon into Buildroot, and practice the **two distinct remote GDB workflows** (`-s -S` kernel debug vs. `gdbserver` userspace debug).

---

## 1. Mental Model & Theory

1. **Why Device Tree (DTS/DTB)?** x86 PCs use ACPI/PCI discovery; embedded ARM SoCs have dozens of non-discoverable on-chip buses (UART, I2C, SPI, CAN, watchdogs, DMA controllers). A **Device Tree Source (`.dts`)** describes what silicon exists, its MMIO `reg` base address, `interrupts`, and **`compatible`** string—compiled by `dtc` into a binary **`.dtb`** passed to the kernel in register `x0`.
2. **Critical QEMU `-dtb` Footgun:** Passing `-dtb custom.dtb` disables QEMU's automatic DTB generation. If you change `-m`, `-smp`, `-append`, or attach new VirtIO devices later, boot will silently break unless you re-dump the DTB with the **exact same QEMU flags**!
3. **Two Separate Remote GDB Workflows (Never Conflate Them!):**
   - **QEMU `-s -S` stub (port 1234):** Freezes the *virtual CPU* before instruction 1. Used for early bootloader & Linux kernel debugging (`gdb-multiarch vmlinux` with `nokaslr` in kernel `bootargs`).
   - **`gdbserver` inside the guest (over forwarded TCP):** Debugs **userspace processes** (your C++17 daemons, deadlocks, segfaults) cleanly with full thread/symbol awareness.

---

## 2. Lab Plan (WSL2 Ubuntu)

### Step A — Dump, Edit & Recompile QEMU's Device Tree
1. Dump QEMU's exact runtime DTB using the **exact** flags from your Unit 1.1.1 launch script:
   ```bash
   qemu-system-aarch64 ... -machine virt,dumpdtb=virt.dtb
   dtc -I dtb -O dts -o virt.dts virt.dtb
   ```
2. Inspect `virt.dts` and locate the **PL011 UART** (`arm,pl011`), **GICv3** (`arm,gic-v3`), and **`virtio-mmio`** nodes.
3. Add two custom nodes (used directly by your Linux kernel driver in **Module 1.2**!):
   - A `reserved-memory` subnode (e.g., 64 KB carve-out). *(ARM64 note: add `no-map;` if we want `ioremap()` in Unit 1.2.2; without `no-map;`, ARM64 rejects `ioremap()` on linear-mapped RAM and requires `memremap(..., MEMREMAP_WB)`.)*
   - A platform device node:
     ```dts
     mock_sensor {
         compatible = "auto,mock-sensor";
         status = "okay";
         /* linked to our reserved-memory phandle */
     };
     ```
4. Recompile `dtc -I dts -O dtb -o virt-custom.dtb virt.dts`, boot QEMU with `-dtb virt-custom.dtb`, and verify inside Linux:
   ```sh
   ls /proc/device-tree/mock_sensor
   cat /proc/device-tree/mock_sensor/compatible; echo
   ```

### Step B — Package a C++17 Daemon into Buildroot Overlay (Mode 2: `TODO`)
- Hand-type a minimal C++17 daemon (with a deliberate mutex-deadlock trigger flag `--hang`) and place it + a BusyBox init script (`/etc/init.d/S99mockd`) into a Buildroot `BR2_ROOTFS_OVERLAY` directory so it auto-starts on boot.

### Step C — Practice BOTH Remote GDB Workflows
1. **Kernel early-boot (`-s -S`):** Boot QEMU with `-s -S` and `nokaslr` in `-append`, connect `gdb-multiarch output/build/linux-*/vmlinux`, run `target remote :1234`, set `hb start_kernel`, hit `continue`, and inspect registers/backtrace at kernel entry.
2. **Userspace hang (`gdbserver`):** Forward a TCP port in QEMU (`hostfwd=tcp::2345-:2345`), run `gdbserver :2345 /usr/bin/mockd --hang` inside the guest, attach `gdb-multiarch` from WSL2, inspect threads (`info threads`, `thread apply all bt`), and pinpoint the exact deadlock line.

---

## 3. Check Questions
1. Why can passing `-dtb virt-custom.dtb` break QEMU boot if you later change `-m 512M` to `-m 1G`?
2. How does the Linux kernel know *which* driver should manage a node in the Device Tree?
3. When a userspace C++ daemon hangs at boot inside QEMU, why should you use `gdbserver` instead of QEMU's `-s -S`?

## Answers:
1. 
2. 
3. 
