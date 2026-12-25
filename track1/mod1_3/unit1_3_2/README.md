# Unit 1.3.2 — QNX SDP 8.0 Setup (With WSL2 `/dev/kvm`), Target Bring-Up & POSIX Portability

> **Track:** Track 1 · **Module:** 1.3 (QNX Neutrino 8.0 Microkernel RTOS & SMP Mechanics)
> **Status:** Pre-generated README *(exact QNX Everywhere download/QEMU flags verified live when we reach Module 1.3)*
> **Goal:** Activate your free **QNX Everywhere** non-commercial license, boot **QNX Neutrino 8.0** fast via your already-confirmed WSL2 **`/dev/kvm`**, cross-compile & deploy a multi-threaded C++17 POSIX SMP workload with `qcc`, and port one tiny open-source C/C++ utility.

---

## 1. Host Topology Plan (Optimized for x86_64 Windows 11 + WSL2)

Your `env_check.sh` confirmed **`/dev/kvm` is already present** on your Ryzen 7 6800H x86_64 WSL2 host! That gives you a huge advantage over Apple Silicon macOS (zero ARM emulation friction):
- **CLI Build & QEMU Target (WSL2 x86_64):** Install QNX SDP 8.0 Linux x86_64 Host Tools (and ensure your user is in the `kvm` group: `sudo usermod -aG kvm $USER`) so QNX 8.0 x86_64 QEMU runs at **near-native KVM speed** (`qemu-system-x86_64 -enable-kvm ...`).
- **Momentics IDE / System Profiler GUI (Windows 11 Native):** Install Momentics natively on Windows 11 (for Unit 1.3.3 `.kev` trace viewing) rather than fighting WSLg Eclipse/OAuth/HiDPI bugs. *(Alternatively, full native Windows 11 QNX SDP 8.0 + WHPX QEMU is also officially supported.)*
- **QSTI Caveat (from Study Guide):** If using QNX Quick Start Target Image (`QSTI`) release `805r1` or older, apply the documented **eMudhra CA** fix on the QNX developer portal before TLS/package operations.

---

## 2. Lab Plan

### Step A — Activate QNX Everywhere & Boot QNX 8.0 in QEMU
1. Create a free `myQNX` account at `qnx.software` and activate the **QNX Everywhere** non-commercial license (covers SDP 8.0 + QNX Developer Desktop + Hypervisor 8.0).
2. Source the SDP environment (`source ~/qnx800/qnxsdp-env.sh`) and record `QNX_HOST`/`QNX_TARGET` in `progress_tracker.md`.
3. Boot the QNX 8.0 x86_64 QEMU target with `-enable-kvm -smp 4 -m 1G` and verify SSH/`scp` + `uname -a` + `pidin info` (shows SMP CPUs and microkernel version!).

### Step B — Build & Deploy an SMP-Pinned C++17 POSIX Workload (Mode 1 & Mode 2 `TODO`)
Hand-type a compact C++17 POSIX producer-consumer program (`qnx_smp_lab.cpp`):
- Two worker threads using `SCHED_FIFO` / `SCHED_RR` (`pthread_attr_setschedpolicy`).
- Explicitly pin Producer to CPU 1 and Consumer to CPU 2 using QNX **`ThreadCtl(_NTO_TCTL_RUNMASK, ...)`** (leaving CPU 0 for system/SSH).
- Cross-compile with `q++ -Vgcc_ntox86_64_cxx -std=c++17 -Wall -Wextra -Werror` *(in QNX SDP 8.0, `q++` is the C++ driver; `qcc` defaults to C mode unless `-lang-c++` is passed)*, deploy via `scp`, and inspect live threads & priorities inside QNX using `pidin threads`!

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
