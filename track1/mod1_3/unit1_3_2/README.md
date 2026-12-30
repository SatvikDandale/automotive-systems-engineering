# Unit 1.3.2 — QNX SDP 8.0 Setup (With WSL2 `/dev/kvm`), Target Bring-Up & POSIX Portability

> **Track:** Track 1 · **Module:** 1.3 (QNX Neutrino 8.0 Microkernel RTOS & SMP Mechanics)
> **Status:** Pre-generated README *(exact QNX Everywhere download/QEMU flags verified live when we reach Module 1.3)*
> **Goal:** Activate your free **QNX Everywhere** non-commercial license, boot **QNX Neutrino 8.0** fast via your already-confirmed WSL2 **`/dev/kvm`**, cross-compile & deploy a multi-threaded C++17 POSIX SMP workload with `qcc`, and port one tiny open-source C/C++ utility.

---

## 1. Host Topology Plan *(Overview Only — No Commands to Run Here)*

Your `env_check.sh` confirmed **`/dev/kvm` is already present** on your Ryzen 7 6800H x86_64 WSL2 host! That gives you a huge advantage over Apple Silicon macOS (zero ARM emulation friction):
- **CLI Build & QEMU Target (WSL2 x86_64):** Install QNX SDP 8.0 Linux x86_64 Host Tools so QNX 8.0 x86_64 QEMU runs at **near-native KVM speed** (`qemu-system-x86_64 -enable-kvm ...`).
- **Momentics IDE / System Profiler GUI (Windows 11 Native):** Install Momentics natively on Windows 11 (for Unit 1.3.3 `.kev` trace viewing) rather than fighting WSLg Eclipse/OAuth/HiDPI bugs. *(Alternatively, full native Windows 11 QNX SDP 8.0 + WHPX QEMU is also officially supported.)*
- **QSTI Caveat (from Study Guide):** If using QNX Quick Start Target Image (`QSTI`) release `805r1` or older, apply the documented **eMudhra CA** fix on the QNX developer portal before TLS/package operations.

---

## 2. Lab Plan

### Step A — Verify `/dev/kvm`, Activate QNX Everywhere & Boot QNX 8.0 in QEMU
1. **Check & add your WSL2 user to the `kvm` group** (so `qemu-system-x86_64 -enable-kvm` works without `sudo`):
   ```bash
   ls -l /dev/kvm
   groups
   # Only if "kvm" is NOT listed in `groups` above:
   sudo usermod -aG kvm $USER
   # Then exit and reopen WSL2 so the new group takes effect, and verify:
   id -nG | grep kvm
   ```
2. **Create a free `myQNX` account** at `qnx.software` and activate the **QNX Everywhere** non-commercial license (covers SDP 8.0 + QNX Developer Desktop + Hypervisor 8.0).
   - Install **QNX Software Center** and download **QNX SDP 8.0** (Linux x86_64 Host Tools on WSL2; optionally Momentics GUI natively on Windows 11).
3. **Source the SDP environment on WSL2 and verify:**
   ```bash
   source ~/qnx800/qnxsdp-env.sh
   env | grep -E "^QNX_(HOST|TARGET)="
   q++ --version
   ```
   *(Record `QNX_HOST` / `QNX_TARGET` in `progress_tracker.md` once verified.)*
4. **Boot the QNX 8.0 x86_64 QEMU target with KVM:**
   ```bash
   qemu-system-x86_64 \
     -enable-kvm -cpu host -smp 4 -m 2G \
     -drive file="$HOME/qnx800/images/qemu/qemu/output/disk-qemu",if=ide,format=raw \
     -netdev user,id=net0,hostfwd=tcp::2222-:22 \
     -device virtio-net-pci,netdev=net0 \
     -nographic
   ```
   *(Verified 2026-12-29: boots straight to `[root@qnxqemu ~]#`, 4 cores @ 3103 MHz, 2 GB RAM, `Processes: 24, Threads: 140`, QNX 8.0.0 `procnto-smp-instr`!)*
   Once booted, verify:
   ```sh
   uname -a
   pidin info    # Shows SMP CPUs and microkernel version!
   ```

### Step B — Build & Deploy an SMP-Pinned C++17 POSIX Workload (Mode 1)
In `~/automotive-labs/mod1_3/unit1_3_2/`:
1. Hand-type [qnx_smp_lab.cpp](./qnx_smp_lab.cpp):
   - Spawns a **Producer** (`SCHED_FIFO` prio 60, pinned to **CPU 1**) and a **Consumer** (`SCHED_FIFO` prio 62, pinned to **CPU 2**) using QNX's **`ThreadCtl(_NTO_TCTL_RUNMASK, ...)`**.
   - Passes 500 timestamped messages through a mutex + condition-variable bounded ring buffer (`CLOCK_MONOTONIC`).
   - Leaves **CPU 0** free for system processes / SSH / `pidin`, and holds briefly so you can observe live priorities & core assignments in `pidin threads`!
2. Cross-compile on WSL2 (after `source ~/qnx800/qnxsdp-env.sh`):
   ```bash
   mkdir -p ~/automotive-labs/mod1_3/unit1_3_2
   cd ~/automotive-labs/mod1_3/unit1_3_2
   source ~/qnx800/qnxsdp-env.sh
   q++ -Vgcc_ntox86_64_cxx -std=c++17 -D_QNX_SOURCE -Wall -Wextra -Wconversion -Werror -O2 \
     qnx_smp_lab.cpp -o qnx_smp_lab
   file qnx_smp_lab
   ```
3. Deploy into QNX (in a second WSL2 terminal while QEMU is running):
   ```bash
   scp -P 2222 qnx_smp_lab qnxuser@localhost:/tmp/qnx_smp_lab
   ```
   *(Default `qnxuser` password on QSTI is `qnxuser`; root SSH login is disabled by default.)*
4. Run inside QNX and inspect live SMP threads:
   ```sh
   chmod +x /tmp/qnx_smp_lab
   /tmp/qnx_smp_lab &
   sleep 1
   pidin threads | grep -E "pid|qnx_smp_lab"
   wait
   ```

### Step C — POSIX Portability Mini-Drill (Mode 3)
Pick one small standalone open-source C/C++ utility (e.g., a tiny JSON parser or checksum/ring-buffer CLI ~200 lines), cross-compile it with CMake toolchain file / `qcc` for QNX 8.0, note any Linux-specific APIs that needed POSIX equivalents (e.g., `sched_setaffinity` vs `ThreadCtl`), and run it on the QNX target.

---

## 3. Check Questions
1. Why is `qcc` used instead of calling raw `gcc` directly when cross-compiling for QNX SDP 8.0?
2. What QNX command lets you inspect running processes, threads, priorities, and CPU assignments (similar to Linux `ps -eLf` / `top`)?
3. What portability difference did you hit between Linux POSIX and QNX POSIX (e.g., CPU pinning or header differences)?

## Answers:
1. 
2. 
3. 
