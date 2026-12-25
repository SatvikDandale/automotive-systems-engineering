# Unit 1.1.1 — Cross-Compilation, Buildroot `2025.02 LTS` & First QEMU ARM64 Boot

> **Track:** Track 1 · **Module:** 1.1 (Boot Chain, Device Tree & Embedded Linux Builds)
> **Status:** Pre-generated README *(exact menuconfig paths/scripts will be verified live when we start Module 1.1)*
> **Goal:** Cross-compile a custom ARM64 Linux kernel + minimal rootfs using **Buildroot `2025.02 LTS`** (pre-loaded with Module 1.2 debug/RT tools), boot it in `qemu-system-aarch64`, and verify your own cross-compiled C++17 binary inside the guest.

---

## 1. Mental Model & Theory

1. **Host vs. Target (Cross-Compilation):** Your WSL2 laptop is **x86_64** (host); most automotive SoCs (Qualcomm SA8295P, NVIDIA Orin, R-Car) are **ARM64 / `aarch64`** (target). A cross-compiler (`aarch64-linux-gnu-g++`) runs on x86_64 but emits ARM64 ELF binaries linked against a target **sysroot** (target headers + target `libc`/`libstdc++`).
2. **Rootfs Formats:**
   - `initramfs` / `cpio`: compressed RAM disk unpacked at boot (super fast for QEMU labs).
   - `ext4`: writable block filesystem (used with `virtio-blk` or eMMC).
   - `squashfs`: compressed read-only rootfs (standard in hardened automotive A/B OTA partitions).
3. **Why Buildroot `2025.02 LTS` First:** Buildroot compiles toolchain + kernel + BusyBox + target packages from a clean `make menuconfig` tree in ~15–25 minutes on a 16-core Ryzen 7, making it our fast daily driver for Modules 1.1 and 1.2. *(Do not use non-LTS snapshots or build on `/mnt/c/`.)*

**Cloud Anchor:** Think of Buildroot as a minimal `Dockerfile FROM scratch` for an entire Linux OS + kernel—except built cleanly from C/C++ source with full visibility into every binary and kernel config option.

---

## 2. Lab Plan (WSL2 Ubuntu — `~/automotive-labs/mod1_1`)

### Step A — Install Module 1.1 Prerequisites (Just-In-Time)
```bash
sudo apt update && sudo apt install -y \
  qemu-system-arm qemu-system-misc gdb-multiarch device-tree-compiler \
  gcc-aarch64-linux-gnu g++-aarch64-linux-gnu \
  bc bison flex libssl-dev libelf-dev cpio rsync unzip file wget
```
*(Verify `qemu-system-aarch64 --version`.)*

### Step B — Build Buildroot `2025.02 LTS` for `qemu_aarch64_virt`
Inside `~/automotive-labs/mod1_1/`:
1. Fetch the **Buildroot `2025.02 LTS`** tarball (or shallow git tag) into `~/automotive-labs/buildroot`.
2. Load baseline config: `make qemu_aarch64_virt_defconfig`
3. Pre-enable the target tools we need across Modules 1.1 & 1.2 via `make menuconfig` (avoiding broken WSL2 host `linux-tools`!):
   - `BR2_PACKAGE_GDB=y` + `BR2_PACKAGE_GDB_SERVER=y` (`gdbserver` for userspace debug)
   - `BR2_PACKAGE_TRACE_CMD=y` (`ftrace` recorder)
   - `BR2_LINUX_KERNEL_TOOL_PERF=y` (`perf` built cleanly for our exact ARM64 kernel!)
   - `BR2_PACKAGE_STRESS_NG=y` (noisy-neighbor load generator)
   - `BR2_PACKAGE_RT_TESTS=y` (`cyclictest` RT ground-truth)
   - `BR2_TOOLCHAIN_BUILDROOT_CXX=y` (target `libstdc++` for our C++17 binaries)
4. Enable kernel debug & ftrace configs via `make linux-menuconfig`:
   - `CONFIG_DEBUG_INFO_DWARF_TOOLCHAIN_DEFAULT=y` (under *Kernel hacking → Compile-time checks → Debug information*)
   - `CONFIG_FTRACE=y`, `CONFIG_FUNCTION_GRAPH_TRACER=y`, `CONFIG_IRQSOFF_TRACER=y`, and `CONFIG_PREEMPT_TRACER=y` *(requires `CONFIG_PREEMPT=y` or `PREEMPT_DYNAMIC`)*
5. Build with plain **`make`** *(never pass top-level `make -j$(nproc)` in Buildroot unless experimental `BR2_PER_PACKAGE_DIRECTORIES=y` is enabled—Buildroot already parallelizes each package internally via `BR2_JLEVEL=0`!)*. Record output paths (`output/images/Image`, `rootfs.ext4`, kernel `KDIR`) in `progress_tracker.md`.

### Step C — First QEMU ARM64 Boot & Timing Capture
Boot using Buildroot's generated `start-qemu.sh` (or explicit `qemu-system-aarch64 -M virt -cpu cortex-a57 -smp 2 -m 512M -nographic ...`):
- Log in as `root` inside QEMU.
- Capture boot timestamps: `dmesg | head -n 20` and `dmesg | grep -E "Booting Linux|Freeing unused|Run /sbin/init"`.
- Confirm target tools exist inside the guest: `which gdbserver trace-cmd perf cyclictest stress-ng`.
- *(Exit QEMU cleanly with `Ctrl-A` then `X`.)*

### Step D — Cross-Compile a Minimal C++17 Binary (Mode 3: From Scratch)
Write a ~15-line C++17 program (`hello_arm64.cpp`) printing `uname` machine architecture and a `std::array` sum, cross-compile it using Buildroot's toolchain (`output/host/bin/aarch64-buildroot-linux-gnu-g++`) with `-Wall -Wextra -Werror`, verify `file` / `readelf -h` reports **AArch64**, and run it inside QEMU!

---

## 3. Check Questions
1. Why did we build `perf` and `trace-cmd` inside Buildroot instead of installing Ubuntu's `linux-tools` on WSL2?
2. What does `readelf -h` show differently between your Unit 1.0.2 binary and `hello_arm64`?
3. Why did Buildroot's `qemu_aarch64_virt_defconfig` jump straight to the Linux kernel without showing a U-Boot prompt?

## Answers:
1. 
2. 
3. 
