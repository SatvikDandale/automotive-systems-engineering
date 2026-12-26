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

**1. Install `libncurses-dev` (needed for `make menuconfig` UI):**
```bash
sudo apt install -y libncurses-dev
```

**2. Clone Buildroot `2025.02` LTS into `~/automotive-labs/buildroot` (native ext4, NOT `/mnt/c`):**
```bash
mkdir -p ~/automotive-labs/mod1_1
cd ~/automotive-labs
git clone --depth 1 --branch 2025.02.x https://gitlab.com/buildroot.org/buildroot.git
cd ~/automotive-labs/buildroot
```
*(If `git clone` fails due to a tag/branch name mismatch, grab the tarball instead: `wget https://buildroot.org/downloads/buildroot-2025.02.tar.xz && tar -xf buildroot-2025.02.tar.xz && mv buildroot-2025.02 buildroot`.)*

**3. Load the default ARM64 QEMU config:**
```bash
make qemu_aarch64_virt_defconfig
```

**4. Open `menuconfig` and enable our Module 1.1–1.2 tools:**
```bash
make menuconfig
```
Inside `menuconfig`, press **`/`** to search for each symbol below (it shows the exact menu path and lets you jump straight to it!), then press **`Y`** to enable it:
- `BR2_TOOLCHAIN_BUILDROOT_CXX` *(enables target `libstdc++` for our C++17 apps)*
- `BR2_PACKAGE_GDB` and `BR2_PACKAGE_GDB_SERVER` *(userspace remote debug)*
- `BR2_PACKAGE_TRACE_CMD` *(`ftrace` CLI recorder)*
- `BR2_PACKAGE_LINUX_TOOLS_PERF` *(`perf` built against our exact kernel; leave `_SCRIPTS`/`_TUI` off to keep builds lean)*
- `BR2_PACKAGE_STRESS_NG` *(noisy-neighbor load generator)*
- `BR2_PACKAGE_RT_TESTS` *(`cyclictest` RT latency ground truth)*

Press **`Save`** → **`Exit`**.

**5. Enable kernel debug & `ftrace` configs:**
> **WSL2 Note (spaces in `$PATH`):** WSL2 appends Windows paths like `/mnt/c/Program Files/...` to `$PATH`, which Buildroot rejects. Reset `PATH` for this shell before running `make`:
> ```bash
> export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
> ```
```bash
make linux-menuconfig
```
*(Note: the first time you run `make linux-menuconfig`, Buildroot will download the cross-toolchain + kernel source first—that takes a few minutes before the blue menu opens.)*
Press **`/`** to search (**without** the `CONFIG_` prefix!) and enable:
- `DEBUG_KERNEL` *(enable this first—it unlocks the debug info & tracer menus below!)*
- `DEBUG_INFO_DWARF_TOOLCHAIN_DEFAULT` *(inside `Compile-time checks and compiler options ---> Debug information ---> Rely on the toolchain's implicit default DWARF version`)*
- `FTRACE`
- `FUNCTION_GRAPH_TRACER`
- `IRQSOFF_TRACER`
- `PREEMPT_TRACER` *(if it shows `depends on`, enable `PREEMPT` first)*

Press **`Save`** → **`Exit`**.

**6. Build the whole image (plain `make` — do NOT add `-j`!):**
```bash
make
```
*(Buildroot automatically parallelizes each package internally via `BR2_JLEVEL=0`. On your 16-core Ryzen 7, expect **~15–25 minutes** the first time. Subsequent rebuilds take seconds!)*

When it finishes, verify the output artifacts exist:
```bash
ls -lh output/images/
```
You should see `Image`, `rootfs.ext4`, and `start-qemu.sh`.

### Step C — First QEMU ARM64 Boot & Timing Capture
```bash
./output/images/start-qemu.sh
```
*(Login: `root`, no password. Exit QEMU anytime with **`Ctrl-A`**, release both, then press **`X`**.)*

Once logged in inside QEMU, run:
```bash
dmesg | head -n 20
dmesg | grep -E "Booting Linux|Freeing unused|Run /sbin/init"
which gdbserver trace-cmd perf cyclictest stress-ng
```

### Step D — Cross-Compile a Minimal C++17 Binary (Mode 3: From Scratch)
Write a ~15-line C++17 program (`~/automotive-labs/mod1_1/hello_arm64.cpp`) printing the machine architecture (`uname()` from `<sys/utsname.h>`) and a `std::array` sum, then cross-compile with Buildroot's toolchain:
```bash
cd ~/automotive-labs/mod1_1
~/automotive-labs/buildroot/output/host/bin/aarch64-buildroot-linux-gnu-g++ \
  -std=c++17 -Wall -Wextra -Werror -O2 hello_arm64.cpp -o hello_arm64
file hello_arm64
readelf -h hello_arm64 | grep Machine
```
Confirm `Machine: AArch64`! *(We'll copy it into the guest via a quick Buildroot overlay or `scp`/shared dir in Unit 1.1.3.)*

---

## 3. Check Questions
1. Why did we build `perf` and `trace-cmd` inside Buildroot instead of installing Ubuntu's `linux-tools` on WSL2?
2. What does `readelf -h` show differently between your Unit 1.0.2 binary and `hello_arm64`?
3. Why did Buildroot's `qemu_aarch64_virt_defconfig` jump straight to the Linux kernel without showing a U-Boot prompt?

## Answers:
1. We want a arm64 build and my machine is a linux x86_64 arch
2. readelf gives machine data and since the arc has changed basically means machine has changed
3. Not sure. Answer from AI: we are passing -kernel output/images/Image directly to QEMU so it knows to copy this image directly into RAM and generate device tree automatically - jumping straight into kernel - no U-boot.
