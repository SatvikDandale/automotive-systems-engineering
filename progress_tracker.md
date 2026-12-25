# Automotive Systems Transition — Living Progress Tracker

> **Purpose:** Single source of truth so you can fork or start a new conversation anytime and immediately pick up with zero lost context.
> **Last Updated:** 2026-12-25
> **Active Track:** Track 1 — Real-Time Systems, OS & Hypervisor Engineering
> **Study Plan:** [track1_study_plan.md](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1_study_plan.md)

---

## 1. Resume Point (Start Here in Any New Conversation)

- **Current Module & Unit:** **Module 1.0 → Unit 1.0.4** ([README.md](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_0/unit1_0_4/README.md))
- **Current Sub-Step:** `Files Ready — Waiting for User Run & Check Answers`
- **Open Questions / In-Flight Debug State:** Unit 1.0.3 completed (bonus real catches: `std::vector` eager zero-fill, `volatile` in `touch_pages`, and silent positional struct swap in `Faults`). Ready for Unit 1.0.4.
- **Locked Plan Decisions:**
  - **Minimal chat dependency:** Every unit lives in its own folder under `track1/modX_Y/unitX_Y_Z/` with standalone `README.md` + runnable code/scripts.
  - Host: **x86_64 Windows 11, 16 GB RAM + WSL2 Ubuntu**.
  - Scope: **Full Module 1.0 (Units 1.0.1–1.0.5)** through **Module 1.4**.
  - **Hardened A/B OTA & Watchdog Lifecycle** deferred to **Cross-Track Finale** after Track 2.
  - **Hands-on Rust** deferred to Track 2 (`iceoryx2`).
  - **Independent Review Rule:** Always invoke an unbiased subagent to audit major plans, curricula, and complex labs/benchmarks.

---

## 2. Host & Toolchain Facts (Fill Once, Reuse Across Forked Chats)

| Property | Value | Notes |
|---|---|---|
| Host OS & RAM | Windows 11 x86_64, 16 GB RAM | Confirmed. |
| CPU Model & Logical Cores | AMD Ryzen 7 6800H (16 logical cores) | Plenty for `taskset` pinning & `PARALLEL_MAKE`. |
| WSL2 Ubuntu Version & Kernel | Ubuntu 22.04.5 LTS (`6.6.87.2-microsoft-standard-WSL2`) | Confirmed via `env_check.sh`. |
| Free Disk on WSL2 ext4 (`~`) | 947 GB free / 1007 GB total | Zero disk constraint for Buildroot/Yocto. |
| `.wslconfig` Settings | Default (`7.4Gi` RAM visible in WSL2) | Tune `memory`/`swap` only if Unit 1.1.4 Yocto needs it. |
| `g++` / `cmake` / `ninja` Versions | `g++ 11.4.0` / `cmake 3.22.1` / `ninja 1.10.1` | Also pre-installed: `gdb 12.1`, `strace 5.16`, `readelf 2.38`, `clang-tidy 14.0.0`, `cppcheck 2.7`, `pytest 9.2.0`. |
| Buildroot / Target Kernel Version | `Not Built` | Target `2025.02 LTS` in Unit 1.1.1. |
| `/dev/kvm` Available in WSL2 | **Yes** (`crw-rw---- root kvm 10, 232`) | Ready for Module 1.3 (QNX x86_64) & Module 1.4 (L2 QEMU-KVM). |
| QNX SDP 8.0 / Momentics | `Not Installed` | Deferred until Module 1.3 (CLI/QEMU in WSL2, Momentics on Win11). |

---

## 3. Active Workspace & Artifact Paths Registry

*(Pin exact paths here as we build them so Modules 1.1 → 1.2 → 1.4 and forked chats never hunt for files.)*

| Artifact | Path | Created In |
|---|---|---|
| Windows Docs Workspace | `c:\Users\satvi\OneDrive\Desktop\C++\automotive\` | Setup |
| WSL2 Lab Root (ext4) | `~/automotive-labs/` *(to create)* | Unit 1.0.1 |
| Buildroot Output Dir | `TBD` | Unit 1.1.1 |
| Kernel Build Dir (`KDIR`) | `TBD` | Unit 1.1.1 / 1.2.1 |
| Standalone U-Boot Binary | `TBD` | Unit 1.1.2 |
| Custom Device Tree (`.dts`/`.dtb`) | `TBD` | Unit 1.1.3 |
| Reusable QEMU ARM64 Launch Script | `TBD` | Unit 1.1.1 |
| QNX SDP Root (`QNX_HOST`/`QNX_TARGET`) | `TBD` | Unit 1.3.2 |

---

## 4. Completed Baseline (Pre-Track 1)

- [x] **Modules 1–10 Breadth & Minimal C Sims** — Summary in [automotive_software_systems_complete_breadth_summary_modules_1_10.md](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/automotive_software_systems_complete_breadth_summary_modules_1_10.md).
  - *Known gap carried into Track 1:* Module 6 (RTA fixed-point + blocking time $B_i$) was conceptual-only → bridged in **Unit 1.2.3**.

---

## 5. Track 1 Progress Checklist

Legend: `[ ]` Not Started | `[/]` In Progress | `[x]` Completed & Gate Passed | `[-]` Skipped/Deferred

### Module 1.0 — Foundations Bridge: C++17, Systems Binaries, RT Memory & ARMv8-A Literacy
- [x] **1.0.1** Modern C++17 Everyday Idioms, CMake/Ninja & Strict Compiler Discipline (`-Werror`, ASan, UBSan) — [unit1_0_1/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_0/unit1_0_1/README.md)
- [x] **1.0.2** ELF Binaries, Linking (`readelf`/`nm`/`objdump`), Syscalls (`strace`) & Native `gdb` Fluency — [unit1_0_2/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_0/unit1_0_2/README.md)
- [x] **1.0.3** Deterministic Memory, Struct Layout, `mlockall`, Minor/Major Page Faults & `gtest` — [unit1_0_3/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_0/unit1_0_3/README.md)
- [/] **1.0.4** Concurrency, `std::atomic`, TSan, Lock-Free SPSC Ring Buffer & Static Analysis (`clang-tidy`/`cppcheck`) — [unit1_0_4/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_0/unit1_0_4/README.md)
- [ ] **1.0.5** ARMv8-A Hardware Literacy (EL0–EL3, MMU/SMMU, GICv3, DMA, MMIO) + PL011 Code Read (Bootlin Elixir) — [unit1_0_5/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_0/unit1_0_5/README.md)
- [ ] **Gate 1.0** Passed (`volatile` vs atomics, ELF/GDB diagnosis, TSan-clean queue fix, SMMU DMA walkthrough)

### Module 1.1 — Boot Chain, Secure Boot, Device Tree & Embedded Linux Builds
- [ ] **1.1.1** Cross-Compilation, Buildroot `2025.02 LTS` (w/ `perf`/`trace-cmd`/`cyclictest`/`gdbserver`) & First QEMU ARM64 Boot — [unit1_1_1/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_1/unit1_1_1/README.md)
- [ ] **1.1.2** ARMv8 Boot Chain, Standalone U-Boot (`qemu_arm64_defconfig`), FIT Verified Boot & `image-fit-sig.c` Read — [unit1_1_2/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_1/unit1_1_2/README.md)
- [ ] **1.1.3** Device Tree (DTS/DTB + `reserved-memory`), Custom Package & Kernel (`-s -S`) vs. Userspace (`gdbserver`) Debug — [unit1_1_3/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_1/unit1_1_3/README.md)
- [ ] **1.1.4** Yocto LTS (`5.0`/`6.0`) Targeted Recipe w/ 16 GB Guardrails (`SSTATE_MIRRORS` + `rm_work` + SysVinit, or SOAFEE fallback) — [unit1_1_4/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_1/unit1_1_4/README.md)
- [ ] **Gate 1.1** Passed (Secure Boot whiteboard, `-s -S` vs `gdbserver` & `-dtb` footgun, BitBake/DTB fault diagnosis)

### Module 1.2 — Linux Kernel Internals, Drivers & Real-Time Determinism (`PREEMPT_RT`)
- [ ] **1.2.1** Out-of-Tree Platform/Char Driver & Device Tree Binding (`/dev/mock_sensor`) + `sbsa_gwdt.c`/`dw_wdt.c` Read — [unit1_2_1/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_2/unit1_2_1/README.md)
- [ ] **1.2.2** MMIO (`reserved-memory`/`memremap`), Synthetic IRQ (`hrtimer` + wait queues), Threaded IRQs & DMA (+ DRM/vGPU breadth) — [unit1_2_2/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_2/unit1_2_2/README.md)
- [ ] **1.2.3** Kernel Locking (`spinlock`/`mutex`/`rt_mutex`/RCU), `PREEMPT_RT`, Mod 6 RTA Blocking Bridge & `rt-mutex-design.rst` Read — [unit1_2_3/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_2/unit1_2_3/README.md)
- [ ] **1.2.4** Kernel Observability & Forensics (`ftrace`/`trace-cmd`, TCG `perf` software/tracepoint events, Oops Decoding, JTAG bridge) — [unit1_2_4/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_2/unit1_2_4/README.md)
- [ ] **1.2.5** Rigorous RT Benchmarking (`cyclictest` ground-truth + custom `SCHED_FIFO` harness under `stress-ng`) — [unit1_2_5/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_2/unit1_2_5/README.md)
- [ ] **Gate 1.2** Passed (`ftrace` root-cause of mystery jitter spike, IRQ context rules, benchmark audit)

### Module 1.3 — QNX Neutrino 8.0 Microkernel RTOS & SMP Mechanics
- [ ] **1.3.1** Microkernel vs. Monolithic Kernel, Synchronous IPC & MCU RTOS Contrast — [unit1_3_1/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_3/unit1_3_1/README.md)
- [ ] **1.3.2** Verify WSL2 `/dev/kvm` Group, QNX SDP 8.0 Setup, QEMU Target Bring-Up & POSIX Portability — [unit1_3_2/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_3/unit1_3_2/README.md)
- [ ] **1.3.3** QNX Resource Manager, Fault Recovery & Momentics SMP Tracing (`.kev` on Windows 11) — [unit1_3_3/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_3/unit1_3_3/README.md)
- [ ] **Gate 1.3** Passed (Linux vs QNX driver cost/blast-radius compare, SMP trace diagnosis)

### Module 1.4 — Type-1 Hypervisors, VirtIO, SMMU & Mixed-Criticality Isolation
- [ ] **1.4.1** ARMv8 EL2 Internals, 4 FFI Pillars (CPU, Stage-2, vGIC, SMMU) & QNX/Xen/KVM Compare — [unit1_4_1/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_4/unit1_4_1/README.md)
- [ ] **1.4.2** PCIe Essentials (BAR/BDF/MSI-X), VirtIO (`virtio_ring.c` read) vs. VFIO/IOMMU/SR-IOV Passthrough — [unit1_4_2/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_4/unit1_4_2/README.md)
- [ ] **1.4.3** Multi-Domain Isolation Lab (2× x86_64 QEMU-KVM L2 via `virtio-net`/`ivshmem` + ARM64 TCG EL2/vGIC check) — [unit1_4_3/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_4/unit1_4_3/README.md)
- [ ] **1.4.4** Track 1 Synthesis Checkpoint (`pytest` Jitter Report + Trace + FMEA/FTA/STPA Defense) — [unit1_4_4/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_4/unit1_4_4/README.md)
- [ ] **Gate 1.4** Passed (VirtIO I/O lifecycle trace, SMMU FFI defense, FMEA adversarial review)

---

## 6. Track 2 & Cross-Track Finale Queue (Deferred Until Track 1 Complete)
- [ ] **Track 2 — Middleware & In-Vehicle Architecture** (`vcan0`/DBC, `vsomeip`/SOME/IP, DoIP/UDS, Wireshark dissectors, `iceoryx2` + Rust, Zenoh, Adaptive AUTOSAR patterns, COVESA VSS + AAOS gRPC VHAL proxy).
- [ ] **Cross-Track Finale — Hardened A/B Boot, Watchdog & OTA Lifecycle** (Dual A/B rootfs, U-Boot `boot-attempts` counter, hardware watchdog, RAUC/SWUpdate signed rollback with middleware health gate, Uptane downgrade analysis, lightweight ASPICE 4.0 traceability table).

---

## 7. Pacing, Mentoring Calibration & Struggled Topics Log
- **Learning Style Note (from Mod 8):** Incremental, minimal labs before multi-variable complexity work best; stagger new tools instead of dumping many in one session.
- **Process Rule:** Always run an unbiased subagent audit on major curricula, architectural plans, and complex labs/benchmarks.
- **Struggled Topics to Revisit:** *(None logged yet.)*

---

## 8. Session Log
| Date | Session Summary | Artifacts / Scratch Labs | Next Step |
|---|---|---|---|
| 2026-12-25 | Audited Modules 1–10 baseline & 33-page Study Guide PDF; drafted Track 1 plan & tracker; ran cold unbiased subagent audit and fixed 8 WSL2/16 GB RAM/QEMU technical traps + pedagogical sequencing gaps. | [track1_study_plan.md](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1_study_plan.md), [progress_tracker.md](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/progress_tracker.md) | Run WSL2 environment check & begin **Unit 1.0.1**. |
