# Unit 1.1.3 — Device Tree (DTS/DTB), Custom Package & Kernel vs. Userspace GDB

> **Track:** Track 1 · **Module:** 1.1 (Boot Chain, Device Tree & Embedded Linux Builds)
> **Goal:** Master Device Tree syntax and `/proc/device-tree`, inject a custom hardware node + `reserved-memory` region that your Module 1.2 driver will bind to, auto-start a custom C++17 daemon inside Buildroot, and practice the **two completely separate remote GDB workflows** (`-s -S` kernel debug vs. `gdbserver` userspace debug).
> **Files in this directory:**
> - [README.md](./README.md) — Theory, step-by-step commands & check questions
> - [mock_sensor_snippet.dts](./mock_sensor_snippet.dts) — Reference DTS nodes (`reserved-memory` + `auto,mock-sensor`)
> - [CMakeLists.txt](./CMakeLists.txt) — Strict C++17 build for `mockd`
> - [mockd.cpp](./mockd.cpp) — Mode 2 (`TODO`) C++17 daemon with a `--hang` mode for `gdbserver` debugging
> - [S99mockd](./S99mockd) — BusyBox SysVinit auto-start script for the Buildroot rootfs overlay

---

## 1. Mental Model & Theory

### 1.1 Why ARM Embedded Linux Uses Device Trees (Instead of ACPI/PCI)
On an x86 PC, buses like PCIe and USB are **self-discoverable** (the CPU asks the bus *"who's plugged in?"*) and firmware provides ACPI tables. On an embedded ARM SoC, most on-chip peripherals (UART, I2C, SPI, CAN controllers, watchdogs, custom ADAS accelerators) sit at fixed physical addresses with **no discovery mechanism**.

A **Device Tree** separates **hardware description** from **driver code**:
- **`.dts` (Device Tree Source):** Human-readable text tree describing CPUs, RAM, and every peripheral.
- **`dtc` (Device Tree Compiler):** Compiles `.dts` → compact binary **`.dtb` (Device Tree Blob)**.
- **Bootloader handoff:** Passes the `.dtb`'s physical address in ARM64 register `x0` to Linux. Linux parses it and exposes the live tree at `/proc/device-tree`.

**The 4 DTS properties you see everywhere:**
- `compatible = "vendor,device";` — The key Linux uses to match a hardware node to a kernel driver's `of_match_table`.
- `reg = <address size>;` — Physical MMIO base address and register-window length (or RAM region).
- `interrupts = <...>;` — Which GIC IRQ line the peripheral triggers.
- `phandle` (`&label`) — A pointer linking one node to another (e.g., pointing our `mock_sensor` node to its `reserved-memory` carve-out).

### 1.2 The QEMU `-dtb` Static-Override Footgun
Normally, QEMU **dynamically generates** a `.dtb` matching your exact `-m` (RAM), `-smp` (CPU count), and `-device` flags. The moment you pass `-dtb virt-custom.dtb`, QEMU **stops generating a DTB** and hands Linux your static file instead!
- **Trap:** If you dumped `virt.dtb` with `-m 512M -smp 2` and later boot with `-m 1G -smp 4 -dtb virt-custom.dtb`, Linux will only see 512 MB / 2 CPUs—or fail to find new VirtIO devices!
- **Rule:** Always dump `virt.dtb` using the **exact same QEMU machine/CPU/RAM/device flags** you boot with.

### 1.3 Two Distinct Remote GDB Workflows (Never Conflate Them!)

| Tool | What It Freezes | Best Used For | Host GDB Binary |
|---|---|---|---|
| **QEMU `-s -S` (TCP :1234)** | The entire **virtual ARM64 CPU** (before instruction 1!) | Early boot, U-Boot, Linux kernel `start_kernel` / drivers (`vmlinux` + `nokaslr`) | `gdb-multiarch vmlinux` |
| **`gdbserver` (inside guest)** | **One Linux userspace process** (the kernel stays running!) | Debugging your C++17 daemons, hangs, threads, and segfaults | `gdb-multiarch mockd` |

Trying to debug a hanging userspace C++ daemon with QEMU `-s -S` is painful because QEMU only sees raw physical CPU state across all processes. Conversely, `gdbserver` cannot run before the kernel boots!

---

## 2. Lab Plan (WSL2 Ubuntu — `~/automotive-labs/mod1_1/unit1_1_3`)

### Step A — Dump, Edit & Recompile QEMU's Device Tree

**1. Dump QEMU's exact runtime DTB (matching our Buildroot VirtIO disk, network, & RAM flags!):**
```bash
mkdir -p ~/automotive-labs/mod1_1/unit1_1_3
cd ~/automotive-labs/mod1_1/unit1_1_3

qemu-system-aarch64 \
  -M virt,dumpdtb=virt.dtb \
  -cpu cortex-a57 -smp 2 -m 512M \
  -drive file="$HOME/automotive-labs/buildroot/output/images/rootfs.ext4",if=none,format=raw,id=hd0 \
  -device virtio-blk-device,drive=hd0 \
  -netdev user,id=net0 \
  -device virtio-net-device,netdev=net0

dtc -I dtb -O dts -o virt.dts virt.dtb
```
*(Notice we used `$HOME/...`—never `~/...` inside `file=`—and included both `virtio-blk` and `virtio-net` so the dumped DTB matches our real boot topology 100%!)*

**2. Inspect `virt.dts` to see real ARM64 hardware nodes:**
```bash
grep -nE "pl011|gic-v3|virtio_mmio|memory@" virt.dts | head -n 20
```

**3. Add our custom `reserved-memory` carve-out + `mock_sensor` node:**
Open `virt.dts` (or make a copy `cp virt.dts virt-custom.dts`) and add the two blocks from [mock_sensor_snippet.dts](./mock_sensor_snippet.dts) inside the root `/ { ... };` node (right before the final `};`).
- **Important ARM64 detail:** `reserved-memory` includes `no-map;` so Linux removes that 64 KB window from its linear RAM map—allowing our Module 1.2 driver to map it cleanly with `ioremap()` (without `no-map;`, ARM64 rejects `ioremap()` on linear-mapped RAM and requires `memremap(..., MEMREMAP_WB)`).

**4. Compile `virt-custom.dtb` and verify inside QEMU:**
```bash
dtc -I dts -O dtb -o virt-custom.dtb virt-custom.dts
```
*(Note: `dtc` will print several harmless warnings about QEMU's own decompiled nodes like `pci` or `fw-cfg`—as long as exit code is `0` and `virt-custom.dtb` is produced, you're good!)*

Boot QEMU with `-dtb virt-custom.dtb`:
```bash
qemu-system-aarch64 \
  -M virt -cpu cortex-a57 -smp 2 -m 512M -nographic \
  -kernel "$HOME/automotive-labs/buildroot/output/images/Image" \
  -dtb "$HOME/automotive-labs/mod1_1/unit1_1_3/virt-custom.dtb" \
  -append "root=/dev/vda console=ttyAMA0" \
  -drive file="$HOME/automotive-labs/buildroot/output/images/rootfs.ext4",if=none,format=raw,id=hd0 \
  -device virtio-blk-device,drive=hd0 \
  -netdev user,id=net0,hostfwd=tcp::2345-:2345 \
  -device virtio-net-device,netdev=net0
```
Inside QEMU (`root`), verify your custom nodes are live in the kernel:
```sh
ls -la /proc/device-tree/mock_sensor
cat /proc/device-tree/mock_sensor/compatible; echo
ls -la /proc/device-tree/reserved-memory/
```
*(Exit QEMU with `Ctrl-A` then `X`.)*

---

### Step B — Cross-Compile `mockd` & Package via Buildroot Overlay (Mode 2: `TODO`)

**1. Hand-type `CMakeLists.txt` and `mockd.cpp`** into `~/automotive-labs/mod1_1/unit1_1_3/mockd/` (fill in the 2 `TODO` lines in [mockd.cpp](./mockd.cpp)), then cross-compile using Buildroot's official `toolchainfile.cmake` with `-DCMAKE_BUILD_TYPE=Debug` (so GDB gets full `-g` line numbers without hardcoding `-O0` inside `CMakeLists.txt`):
```bash
mkdir -p ~/automotive-labs/mod1_1/unit1_1_3/mockd
cd ~/automotive-labs/mod1_1/unit1_1_3/mockd
# Hand-type CMakeLists.txt and mockd.cpp here

cmake -S . -B build -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$HOME/automotive-labs/buildroot/output/host/share/buildroot/toolchainfile.cmake" \
  -DCMAKE_BUILD_TYPE=Debug
cmake --build build
file build/mockd
```

**2. Create a Buildroot rootfs overlay so `mockd` + `/etc/init.d/S99mockd` auto-install into `rootfs.ext4`:**
```bash
mkdir -p ~/automotive-labs/mod1_1/overlay/usr/bin
mkdir -p ~/automotive-labs/mod1_1/overlay/etc/init.d
cp ~/automotive-labs/mod1_1/unit1_1_3/mockd/build/mockd ~/automotive-labs/mod1_1/overlay/usr/bin/mockd
# Hand-type S99mockd inside WSL2 (do NOT copy from Windows /mnt/c — Windows CRLF line endings break #!/bin/sh!)
chmod +x ~/automotive-labs/mod1_1/overlay/etc/init.d/S99mockd
```

**3. Point Buildroot at your overlay and rebuild `rootfs.ext4` (~5 seconds!):**
First print the exact absolute path (Buildroot does NOT expand `~` in `BR2_ROOTFS_OVERLAY`):
```bash
echo "$HOME/automotive-labs/mod1_1/overlay"
```
Then set it in Buildroot:
```bash
cd ~/automotive-labs/buildroot
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
make menuconfig
# Search '/' for BR2_ROOTFS_OVERLAY -> paste the exact path printed above
# Save -> Exit
make
```
*(Because the toolchain and kernel are already built, `make` only regenerates `rootfs.ext4` in a few seconds!)*

---

### Step C — Practice BOTH Remote GDB Workflows

#### Workflow 1: Early-Boot Kernel Debug (`-s -S` + `nokaslr`)
**Terminal 1 (WSL2) — start QEMU frozen at instruction 0 (`-s` listens on `:1234`, `-S` pauses CPU, keeping the exact same VirtIO hardware flags as our DTB!):**
```bash
qemu-system-aarch64 \
  -M virt -cpu cortex-a57 -smp 2 -m 512M -nographic \
  -kernel "$HOME/automotive-labs/buildroot/output/images/Image" \
  -dtb "$HOME/automotive-labs/mod1_1/unit1_1_3/virt-custom.dtb" \
  -append "root=/dev/vda console=ttyAMA0 nokaslr" \
  -drive file="$HOME/automotive-labs/buildroot/output/images/rootfs.ext4",if=none,format=raw,id=hd0 \
  -device virtio-blk-device,drive=hd0 \
  -netdev user,id=net0 \
  -device virtio-net-device,netdev=net0 \
  -s -S
```
*(Why `nokaslr`? Kernel ASLR randomizes symbol addresses so `vmlinux` breakpoints won't match unless disabled during debug!)*

**Terminal 2 (WSL2) — attach `gdb-multiarch` to `vmlinux`:**
```bash
gdb-multiarch ~/automotive-labs/buildroot/output/build/linux-*/vmlinux
```
Inside GDB:
```gdb
(gdb) target remote :1234
(gdb) hb start_kernel
(gdb) continue
(gdb) bt
(gdb) info registers pc sp x0
(gdb) continue
```
**Observe:** Execution stops right at `init/main.c:start_kernel()`, and `bt` shows the ARM64 early boot stack! *(Quit GDB with `quit`, and exit QEMU with `Ctrl-A` then `X`.)*

#### Workflow 2: Userspace Hang Debug (`gdbserver` over TCP :2345)
**Terminal 1 (WSL2) — boot QEMU normally (no `-s -S`, WITH `hostfwd=tcp::2345-:2345`):**
Use the Step A.4 boot command above, log in as `root`, confirm `mockd` auto-started and guest networking is up, then launch a deliberate hanging instance under `gdbserver`:
```sh
pidof mockd            # Confirm S99mockd auto-started (note: start-stop-daemon -b redirects stdout to /dev/null)
ip addr show eth0      # Confirm QEMU user-net gave eth0 an IP (e.g., 10.0.2.15)
gdbserver :2345 /usr/bin/mockd --hang
```

**Terminal 2 (WSL2) — attach `gdb-multiarch` to the unstripped host `mockd` binary:**
*(Why point host `gdb-multiarch` at `build/mockd` instead of copying symbols to target? Buildroot strips debug symbols from target `/usr/bin/mockd` to save flash space, while host `build/mockd` keeps full DWARF debug info—standard embedded workflow!)*
```bash
gdb-multiarch ~/automotive-labs/mod1_1/unit1_1_3/mockd/build/mockd
```
Inside GDB:
```gdb
(gdb) set sysroot ~/automotive-labs/buildroot/output/staging
(gdb) target remote :2345
(gdb) continue
```
Wait 2 seconds while it hangs, press **`Ctrl-C`** in GDB, and inspect every thread:
```gdb
(gdb) info threads
(gdb) thread apply all bt
```
**Observe:** GDB shows both worker threads stuck in `mockd.cpp` with exact file names and line numbers!

---

## 3. Check Questions
1. Why can passing `-dtb virt-custom.dtb` break QEMU boot if you later change `-m 512M` to `-m 1G` or attach a new VirtIO device?
2. How does the Linux kernel know *which* driver should manage our `/proc/device-tree/mock_sensor` node?
3. When a userspace C++ daemon hangs inside QEMU, why should you use `gdbserver` instead of QEMU's `-s -S`—and why did Workflow 1 need `nokaslr`?

## Answers:
1. 
2. 
3. 
