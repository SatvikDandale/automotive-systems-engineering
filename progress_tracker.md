# Automotive Systems Transition — Living Progress Tracker

> **Purpose:** Single source of truth so you can fork or start a new conversation anytime and immediately pick up with zero lost context.
> **Last Updated:** 2026-12-31
> **Active Track:** Track 1 COMPLETE → Ready for **Track 2 — Middleware & In-Vehicle Architecture**
> **Study Plan:** [track1_study_plan.md](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1_study_plan.md)

---

## 1. Resume Point (Start Here in Any New Conversation)

- **Current Module & Unit:** **Track 1 COMPLETE (Modules 1.0–1.4 & Gates 1.0–1.4 Passed!) → Ready to Plan & Start Track 2**
- **Current Sub-Step:** `Track 1 Graduated — Ready for Track 2 Study Plan (CAN/CAN FD, DBC, vsomeip/SOME/IP, DoIP/UDS, iceoryx2 + Rust, Zenoh, Adaptive AUTOSAR, COVESA VSS / AAOS VHAL)`
- **Open Questions / In-Flight Debug State:** Unit 1.4.4 FMEA + Gate 1.4 Staff-Level Design Review Defense passed cleanly (VirtIO Split Virtqueue end-to-end walkthrough, FFI 4+1 pillars, FMEA defense). Optional queued items before/during Track 2: (1) Raw Kernel/RTOS Trace-Reading side-track drills, (2) Optional Raspberry Pi 4B bare-metal QNX Hypervisor 8.0 bonus lab.
- **Locked Plan Decisions:**
  - **Minimal chat dependency:** Every unit lives in its own folder under `track1/modX_Y/unitX_Y_Z/` with standalone `README.md` + runnable code/scripts.
  - Host: **x86_64 Windows 11, 16 GB RAM + WSL2 Ubuntu**.
  - Scope: **Full Module 1.0 (Units 1.0.1–1.0.5)** through **Module 1.4**.
  - **Hardened A/B OTA & Watchdog Lifecycle** deferred to **Cross-Track Finale** after Track 2.
  - **Hands-on Rust** deferred to Track 2 (`iceoryx2`).
  - **Primary Reference Architecture:** **NVIDIA DRIVE OS (Orin / Thor)** — keep Track 1 & 2 intact, add short DRIVE OS mappings in Mod 1.2–1.4 & Track 2 (`dma-buf`/`dma_fence` → `NvSci`, FSI, QNX Safety VM + Linux VM), plus a dedicated DRIVE OS deep dive later.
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
| QNX SDP 8.0 / Momentics | `SDP 8.0 (WSL2) + Momentics 8.0 (Win11)` | `q++` GCC 12.2.0 in WSL2; Momentics System Profiler verified on Win11 (import `.kev` into a General `traces` workspace project—no Win11 SDP needed). |
| Physical Target Hardware | Raspberry Pi 4 (4 GB RAM) | Owned; held in reserve for Mod 1.2.5 / 1.3 / 1.4 real-silicon tests. |

---

## 3. Active Workspace & Artifact Paths Registry

*(Pin exact paths here as we build them so Modules 1.1 → 1.2 → 1.4 and forked chats never hunt for files.)*

| Artifact | Path | Created In |
|---|---|---|
| Windows Docs Workspace | `c:\Users\satvi\OneDrive\Desktop\C++\automotive\` | Setup |
| WSL2 Lab Root (ext4) | `~/automotive-labs/` *(to create)* | Unit 1.0.1 |
| Buildroot Output Dir | `~/automotive-labs/buildroot/output` | Unit 1.1.1 |
| Kernel Build Dir (`KDIR`) | `~/automotive-labs/buildroot/output/build/linux-6.12.27` | Unit 1.1.1 / 1.2.1 |
| Standalone U-Boot Binary | `~/automotive-labs/mod1_1/u-boot/u-boot.bin` | Unit 1.1.2 |
| Custom Device Tree (`.dts`/`.dtb`) | `~/automotive-labs/mod1_1/unit1_1_3/virt-custom.dtb` | Unit 1.1.3 |
| Reusable QEMU ARM64 Launch Script | `~/automotive-labs/buildroot/output/images/start-qemu.sh` | Unit 1.1.1 |
| QNX SDP Root (`QNX_HOST`/`QNX_TARGET`) | `/home/satvik/qnx800/host/linux/x86_64` · `/home/satvik/qnx800/target/qnx` | Unit 1.3.2 |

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
- [x] **1.0.4** Concurrency, `std::atomic`, TSan, Lock-Free SPSC Ring Buffer & Static Analysis (`clang-tidy`/`cppcheck`) — [unit1_0_4/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_0/unit1_0_4/README.md)
- [x] **1.0.5** ARMv8-A Hardware Literacy (EL0–EL3, MMU/SMMU, GICv3, DMA, MMIO) *(userspace `Pl011Regs` sim skipped as redundant after 1.0.5a; `readl`/`writel` covered in Mod 1.2)* — [unit1_0_5/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_0/unit1_0_5/README.md)
  - *Mini-unit added:* [x] **1.0.5a** Essential Bitmasking — [unit1_0_5a_bitmasks/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_0/unit1_0_5a_bitmasks/README.md)
- [x] **Gate 1.0** Passed (`volatile` vs atomics, ELF/GDB diagnosis, TSan-clean queue fix, SMMU DMA walkthrough)

### Module 1.1 — Boot Chain, Secure Boot, Device Tree & Embedded Linux Builds
- [x] **1.1.1** Cross-Compilation, Buildroot `2025.02 LTS` (w/ `perf`/`trace-cmd`/`cyclictest`/`gdbserver`) & First QEMU ARM64 Boot — [unit1_1_1/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_1/unit1_1_1/README.md)
- [x] **1.1.2** ARMv8 Boot Chain, Standalone U-Boot (`qemu_arm64_defconfig`), FIT Verified Boot & `image-fit-sig.c` Read — [unit1_1_2/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_1/unit1_1_2/README.md)
- [x] **1.1.3** Device Tree (DTS/DTB + `reserved-memory`), Custom Package & Kernel (`-s -S`) vs. Userspace (`gdbserver`) Debug — [unit1_1_3/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_1/unit1_1_3/README.md)
- [x] **1.1.4** Yocto LTS (`5.0 Scarthgap`) Targeted Recipe w/ 16 GB Guardrails (`SSTATE_MIRRORS` + `rm_work` + SysVinit, or SOAFEE fallback) — [unit1_1_4/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_1/unit1_1_4/README.md)
- [x] **Gate 1.1** Passed (Secure Boot whiteboard, `-s -S` vs `gdbserver` & `-dtb` footgun, BitBake/DTB fault diagnosis)

### Module 1.2 — Linux Kernel Internals, Drivers & Real-Time Determinism (`PREEMPT_RT`)
- [x] **1.2.1** Out-of-Tree Platform/Char Driver & Device Tree Binding (`/dev/mock_sensor`) + `sbsa_gwdt.c`/`dw_wdt.c` Read — [unit1_2_1/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_2/unit1_2_1/README.md)
- [x] **1.2.2** MMIO (`reserved-memory`/`memremap`), Synthetic IRQ (`hrtimer` + wait queues), Threaded IRQs & DMA (+ DRM/vGPU breadth) — [unit1_2_2/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_2/unit1_2_2/README.md)
- [x] **1.2.3** Kernel Locking (`spinlock`/`mutex`/`rt_mutex`/RCU), `PREEMPT_RT`, Mod 6 RTA Blocking Bridge & `rt-mutex-design.rst` Read — [unit1_2_3/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_2/unit1_2_3/README.md)
- [x] **1.2.4** Kernel Observability & Forensics (`ftrace`/`trace-cmd`, TCG `perf` software/tracepoint events, Oops Decoding, JTAG bridge) — [unit1_2_4/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_2/unit1_2_4/README.md)
- [x] **1.2.5** Rigorous RT Benchmarking (`cyclictest` ground-truth + custom `SCHED_FIFO` harness under `stress-ng`) — [unit1_2_5/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_2/unit1_2_5/README.md)
- [x] **Gate 1.2** Passed (`ftrace` root-cause of 8.92 ms CPU 1 blackout, hard-IRQ/`PREEMPT_RT` rules, `flawed_bench_audit.cpp` 3/3 bugs caught)

### Module 1.3 — QNX Neutrino 8.0 Microkernel RTOS & SMP Mechanics
- [x] **1.3.1** Microkernel vs. Monolithic Kernel, Synchronous IPC & MCU RTOS Contrast — [unit1_3_1/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_3/unit1_3_1/README.md)
- [x] **1.3.2** Verify WSL2 `/dev/kvm` Group, QNX SDP 8.0 Setup, QEMU Target Bring-Up & POSIX Portability — [unit1_3_2/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_3/unit1_3_2/README.md)
- [x] **1.3.3** QNX Resource Manager, Fault Recovery & Momentics SMP Tracing (`.kev` on Windows 11) — [unit1_3_3/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_3/unit1_3_3/README.md)
- [x] **Gate 1.3** Passed (Linux vs QNX driver cost/blast-radius compare, IPC trace walkthrough)

### Module 1.4 — Type-1 Hypervisors, VirtIO, SMMU & Mixed-Criticality Isolation
- [x] **1.4.1** ARMv8 EL2 Internals, 4 FFI Pillars (CPU, Stage-2, vGIC, SMMU) & QNX/Xen/KVM Compare — [unit1_4_1/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_4/unit1_4_1/README.md)
- [x] **1.4.2** PCIe Essentials (BAR/BDF/MSI-X), VirtIO (`virtio_ring.c` read) vs. VFIO/IOMMU/SR-IOV Passthrough — [unit1_4_2/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_4/unit1_4_2/README.md)
- [x] **1.4.3** Multi-Domain Isolation Lab (2× x86_64 QEMU-KVM L2 via `virtio-net`/`ivshmem` + ARM64 TCG EL2/vGIC check) — [unit1_4_3/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_4/unit1_4_3/README.md)
- [x] **1.4.4** Track 1 Synthesis Checkpoint (`pytest` Jitter Report + Trace + FMEA/FTA/STPA Defense) — [unit1_4_4/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_4/unit1_4_4/README.md)
- [x] **Gate 1.4** Passed (VirtIO I/O lifecycle trace, SMMU/temporal FFI defense, FMEA Staff-Level adversarial review) — **TRACK 1 COMPLETE!**

---

## 6. Track 2 & Cross-Track Finale Queue (Deferred Until Track 1 Complete)
- [ ] **Track 2 — Middleware & In-Vehicle Architecture** (`vcan0`/DBC, `vsomeip`/SOME/IP, DoIP/UDS, Wireshark dissectors, `iceoryx2` + Rust, Zenoh, Adaptive AUTOSAR patterns, COVESA VSS + AAOS gRPC VHAL proxy).
- [ ] **Cross-Track Finale — Hardened A/B Boot, Watchdog & OTA Lifecycle** (Dual A/B rootfs, U-Boot `boot-attempts` counter, hardware watchdog, RAUC/SWUpdate signed rollback with middleware health gate, Uptane downgrade analysis, lightweight ASPICE 4.0 traceability table).

---

## 7. Pacing, Mentoring Calibration & Struggled Topics Log
- **Learning Style Note (from Mod 8):** Incremental, minimal labs before multi-variable complexity work best; stagger new tools instead of dumping many in one session.
- **Process Rule:** Always run an unbiased subagent audit on major curricula, architectural plans, and complex labs/benchmarks.
- **Struggled / Deferred Topics to Revisit:**
  - ~~`std::mutex` / `std::lock_guard`~~ → covered in **Unit 1.2.3**.
  - ~~Real Linux MMIO `readl`/`writel` driver code read~~ → covered in **Units 1.2.1–1.2.2**.
  - **Side-Track Practice Queue — Reading Raw Kernel Traces & Forensics Output (`trace-cmd` / `ftrace` / `perf` / Oops):** Deliberate pattern-recognition drills reading raw `trace-cmd report` logs solo (spotting IRQ-off silence windows, missing `tick_nohz_handler` ticks, wakeup→switch gaps, CPU/priority columns) without guided annotations. Schedule as a dedicated side-track practice set after Module 1.2 / during Gate prep.

---

## 8. Session Log
| Date | Session Summary | Artifacts / Scratch Labs | Next Step |
|---|---|---|---|
| 2026-12-25 | Audited Modules 1–10 baseline & 33-page Study Guide PDF; drafted Track 1 plan & tracker; ran cold unbiased subagent audit and fixed 8 WSL2/16 GB RAM/QEMU technical traps + pedagogical sequencing gaps. | [track1_study_plan.md](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1_study_plan.md), [progress_tracker.md](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/progress_tracker.md) | Run WSL2 environment check & begin **Unit 1.0.1**. |
| 2026-12-27 | Fixed Ubuntu 22.04 `python3-websockets` 9.1 incompatibility (`pip install websockets>=10.0,<14`) and `SRC_URI = "file://mockd"`; completed **Unit 1.1.4** & passed **Gate 1.1**. | [unit1_1_4/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_1/unit1_1_4/README.md) | Prep/audit Module 1.2 & begin **Unit 1.2.1**. |
| 2026-12-27 | Fixed `MODULE_LICENSE("Dual MIT/GPL")` & `platform_match()` fallback (`.name = "mock_sensor_drv"`); completed **Unit 1.2.1** (`/dev/mock_sensor` + `sensor_cli` + `sbsa_gwdt.c`). | [unit1_2_1/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_2/unit1_2_1/README.md) | Start **Unit 1.2.2** (MMIO + `hrtimer` + wait queue). |
| 2026-12-27 | Completed **Unit 1.2.2** (caught `count + 1U` & `sizeof(&res)` in `mock_sensor.c` + `UINT64_MAX`/`return false` in `sensor_cli.cpp`; reviewed `i2c-stm32f7.c`, DMA cache direction, `spin_lock_irqsave`). | [unit1_2_2/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_2/unit1_2_2/README.md) | Start **Unit 1.2.3** (`std::mutex` bridge, `spinlock` vs `mutex`, RTA blocking). |
| 2026-12-28 | Completed **Unit 1.2.3** (`std::mutex`/`std::lock_guard`, RTA blocking solver, 8 ms `spin_lock_irqsave` hazard vs `mutex` + `msleep(8)`, `rt_mutex` PI chain & lock stealing). | [unit1_2_3/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_2/unit1_2_3/README.md) | Start **Unit 1.2.4** (`ftrace`/`trace-cmd`, `perf`, Oops decoding). |
| 2026-12-28 | Completed **Unit 1.2.4** (fixed `timer:hrtimer_expire_entry`, removed `taskset`, fixed `oops_exit` name collision; captured 8.36 ms blackout in `trace-cmd`, `mock_ioctl → _raw_spin_unlock_irqrestore` in `perf`, Oops decoded). Added raw trace-reading side-track to queue. | [unit1_2_4/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_2/unit1_2_4/README.md) | Start **Unit 1.2.5** (`cyclictest` + `rt_harness` + `pytest`). |
| 2026-12-29 | Completed **Unit 1.2.5** (`cyclictest` idle 468/1302 µs, stressed 433/3126 µs; `rt_harness` + `pytest` + 8.92 ms CPU 1 blackout trace) & passed **Gate 1.2** (`flawed_bench_audit.cpp` 3/3 bugs). | [unit1_2_5/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_2/unit1_2_5/README.md) | Prep/audit **Module 1.3** (QNX 8.0) & begin **Unit 1.3.1**. |
| 2026-12-29 | Completed **Units 1.3.1–1.3.2** (QNX SDP 8.0 `gcc 12.2.0` + QSTI `procnto-smp-instr` booted via KVM w/ `virtio-net-pci`; built & ran `qnx_smp_lab` w/ `-D_QNX_SOURCE` + `<time.h>` + `ThreadCtl`). | [unit1_3_2/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_3/unit1_3_2/README.md) | Start **Unit 1.3.3** (QNX `/dev/mock_sensor` Resource Manager + `.kev` trace). |
| 2026-12-30 | Completed **Unit 1.3.3** (Momentics 8.0 on Win11 + `traceprinter`, `qnx_mock_sensor.c` w/ `RESMGR_OCB_T` cast, full `one_cat.kev` IPC chain `MSG_SENDV→MSG_REPLYV`, `SIGSEGV` containment/respawn) & passed **Gate 1.3**. | [unit1_3_3/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_3/unit1_3_3/README.md) | Start **Unit 1.4.1** (ARMv8 EL2, 4 FFI Pillars & Hypervisor compare). |
| 2026-12-31 | Completed **Units 1.4.1–1.4.3** (EL2/GICv3/SMMU/Cache Coloring, PCIe/VirtIO `virtio_ring.c`, audited 2-VM KVM isolation lab: `p99` `948 ms`→`244 µs`, `15,083`→`0` missed deadlines across Domain B panic; ARM64 `All CPU(s) started at EL2` + GICv3 verified). | [unit1_4_3/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_4/unit1_4_3/README.md) | Finish **Unit 1.4.4** (FMEA/FTA/STPA + Track 1 Capstone Defense) & **Gate 1.4**. |
| 2026-12-31 | Completed **Unit 1.4.4** (5-row Mixed-Criticality FMEA + FMEA/FTA/STPA) & passed **Gate 1.4** (VirtIO end-to-end transmit walkthrough + Staff-Level FFI/FMEA defense). **Track 1 Officially Complete!** | [unit1_4_4/](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_4/unit1_4_4/README.md) | Draft & audit **Track 2 Study Plan** (Middleware & In-Vehicle Architecture). |
