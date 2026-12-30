# Track 1 Study Plan: Real-Time Systems, OS & Hypervisor Engineering

> **Target Level:** Strong architectural breadth + **SDE2/SDE3-equivalent working proficiency** (able to join an automotive OS/BSP/platform/hypervisor team, navigate production C/C++17 & Linux/QNX codebases, debug boot/driver/tail-latency faults, and reason rigorously about safety/security isolation).
> **Learning Format:** University-style, hands-on-first (**~75%** runnable labs, debugging & structured upstream codebase reading; **~25%** architectural breadth & standards literacy; **0%** deferred specialist topics). Scratch-file & engineering-verification focused—no portfolio polish or demo videos.
> **Primary Production Reference Architecture:** **NVIDIA DRIVE OS (Orin / Thor)** — woven into Modules 1.2–1.4 & Track 2 as short production mappings (`dma-buf`/`dma_fence` → `NvSciBuf`/`NvSciSync`/`NvSciIpc`, Type-1 Hypervisor Safety QNX VM + DRIVE Linux VM, Functional Safety Island FSI), plus a dedicated DRIVE OS deep dive later.
> **Estimated Total Effort:** ~145–175 hours (~12–15 weeks at 10–12 hrs/week, or ~20–24 weeks at 6–8 hrs/week). *(Hardened A/B OTA & Watchdog Lifecycle is deferred to the post-Track-2 Cross-Track Finale so it integrates with middleware. Hands-on Rust / Rust-for-Linux is deferred to Track 2 alongside `iceoryx2`.)*
> **Audit Status:** Independently reviewed and hardened against x86_64 Windows 11 (16 GB RAM) + WSL2 Ubuntu + QEMU TCG/KVM constraints.

---

## 1. Baseline Delta Map (Building on Modules 1–10 Without Repeating)

Your prior breadth study ([automotive_software_systems_complete_breadth_summary_modules_1_10.md](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/automotive_software_systems_complete_breadth_summary_modules_1_10.md)) covered conceptual intuition and minimal single-file C simulations across Modules 1–10. Here is how Track 1 upgrades that baseline without repeating theory:

| Topic | Already Covered (Do Not Repeat Basic Theory) | Track 1 Engineering Upgrade (Hands-On Depth) |
|---|---|---|
| **Scheduling & RT Determinism** | `SCHED_FIFO` concept, priority inversion/inheritance, Mars Pathfinder, RMS, Liu & Layland, EDF vs RMS, conceptual RTA/harmonic periods (Mods 1, 2, 5, 6). | Close the **Module 6 lab gap** (RTA blocking-time math in code right inside Module 1.2), `mlockall`/page-fault elimination, Linux `PREEMPT_RT` internals (threaded IRQs, sleeping spinlocks, `rt_mutex`), `cyclictest` ground-truth checks, and `ftrace`/`perf` root-cause debugging of real kernel jitter spikes. |
| **Secure Boot & Boot Chain** | Chain-of-trust concept: Boot ROM → TF-A (EL3) → U-Boot/UEFI → EL2/EL1, HSM, anti-rollback (Mod 9). | Actual ARMv8 boot bring-up in QEMU (`qemu-system-aarch64`), standalone U-Boot (`qemu_arm64_defconfig`, `bdinfo`/`fdt`/`booti`), FIT verified-boot dissection, Device Tree (DTS/DTB), kernel (`-s -S`) vs. userspace (`gdbserver`) debugging, Buildroot & scoped Yocto LTS builds. |
| **Safety, FFI & Hypervisors** | ISO 26262 ASILs, fail-stop vs fail-operational, lockstep, FFI concept, ISO/SAE 21434, SOTIF (Mods 4, 9, 10). | ARMv8 EL2 stage-2 translation (`VA→IPA→PA`), vGIC, **SMMU/IOMMU** DMA containment, PCIe BAR/MSI-X/SR-IOV, VirtIO vs VFIO passthrough, multi-domain isolation experiments, empirical latency verification under noisy-neighbor faults, FMEA (+ FTA/STPA contrast). |
| **Brand New for Track 1** | *Not yet practiced hands-on.* | **Modern C++17 RT idioms**, **ELF/linking/`strace`/native `gdb`**, sanitizers (ASan/UBSan/TSan) & static analysis, **ARMv8-A hardware literacy**, **Linux kernel modules & platform/char drivers**, **Buildroot & Yocto LTS**, **QNX Neutrino 8.0 & Momentics SMP tracing**, **KVM/QEMU/VirtIO internals**. |

---

## 2. Environment Strategy (x86_64 Windows 11, 16 GB RAM + WSL2 Ubuntu) & Anti-Rabbit-Hole Rules

The [Automotive Systems Transition Study Guide.pdf](file:///c:/Users/satvi/OneDrive/Desktop/C++/automotive/Automotive%20Systems%20Transition%20Study%20Guide.pdf) was authored around native Ubuntu Linux and macOS. Adapting cleanly to **x86_64 Windows 11 (16 GB RAM) + WSL2 Ubuntu** requires **six battle-tested guardrails**:

1. **All Linux builds live on WSL2's native ext4 (`~/automotive-labs`), NEVER `/mnt/c/...`:** Building Buildroot, Linux kernels, or Yocto across Windows's 9P bridge (`/mnt/c`) is 10–50× slower and breaks POSIX symlinks/case-sensitivity. Keep study docs/trackers in this Windows workspace; put code and builds in `~/automotive-labs` inside WSL2.
2. **Staged, Just-In-Time Tooling (Zero Front-Loaded Setup Rabbit Holes):**
   - *Module 1.0 (staggered across Units 1.0.1–1.0.4):* `build-essential`, `g++`, `cmake`, `ninja-build`, `gdb`, `strace`, `binutils` (`readelf`/`nm`/`objdump`), `libgtest-dev`, `libgmock-dev`, `clang-tidy`, `cppcheck`, `python3-pytest`.
   - *Module 1.1:* `qemu-system-aarch64`, `gdb-multiarch`, `device-tree-compiler`, `gcc-aarch64-linux-gnu`, **Buildroot `2025.02 LTS`** (fast daily driver), standalone U-Boot (`qemu_arm64_defconfig`). Targeted **Yocto `5.0 Scarthgap LTS`** or **`6.0 Wrynose LTS`** only at Unit 1.1.4 (**never** EOL Kirkstone 4.0).
   - *Module 1.2:* Do **not** install Ubuntu's `linux-tools` for WSL2 (it fails against WSL2's Microsoft kernel and is x86_64 anyway). Instead, build `perf`, `trace-cmd`, `stress-ng`, `rt-tests` (`cyclictest`), and `gdbserver` **directly into our Buildroot ARM64 target image** alongside kernel ftrace/debug configs.
   - *Module 1.3 (Enable WSL2 `/dev/kvm` BEFORE starting):* Set `nestedVirtualization=true` in `%UserProfile%\.wslconfig` so QNX 8.0 x86_64 QEMU runs near-native instead of slow TCG. Activate free **QNX Everywhere** non-commercial license (`myQNX`) for QNX SDP 8.0. **Clean host split:** run CLI `qcc`/CMake + QEMU target in WSL2 (capturing `.kev` traces via `tracelogger` on `procnto-smp-instr`), and run **Momentics IDE / System Profiler natively on Windows 11** to inspect `.kev` traces (avoiding WSLg Eclipse/OAuth/HiDPI glitches)—or install QNX SDP 8.0 natively on Windows 11. *(If using QSTI `805r1` or older, apply the QNX portal's eMudhra CA fix.)*
   - *Module 1.4:* **Important WSL2 virtualization rule:** WSL2 itself is already a Hyper-V **L1** guest, so QEMU-KVM inside WSL2 is **L2**—do **not** chase fragile L3 nested KVM inside WSL2. Instead, run our **Domain A vs. Domain B latency isolation benchmark** using two side-by-side **x86_64 QEMU-KVM (L2) guests** connected via `virtio-net` (`-netdev socket`, zero root/TAP bridge pain) + `ivshmem-plain` (shared memory), and use **ARM64 QEMU TCG (`-M virt,virtualization=on,gic-version=3`)** strictly for *functional/architectural* EL2 & vGIC inspection.
3. **16 GB RAM & Disk Guardrails for Yocto (Unit 1.1.4):**
   - Never run a cold, un-mirrored Yocto + `systemd` build on 16 GB RAM (50–90 GB non-shrinking `ext4.vhdx` + high OOM risk).
   - Before Unit 1.1.4: verify `>= 80 GB` free disk, configure `%UserProfile%\.wslconfig` conservatively (e.g., `memory=8GB` or `9GB`, `swap=8GB` so Windows 11 stays responsive), mandate **Yocto's official CDN sstate mirror** (`SSTATE_MIRRORS` + `BB_HASHSERVE_UPSTREAM`), enable `INHERIT += "rm_work"`, cap `BB_NUMBER_THREADS`/`PARALLEL_MAKE`, and target `core-image-minimal` with **SysVinit** (not `systemd`).
   - *Clean fallback if disk/RAM is tight:* Run local BitBake recipe parse/`devtool` + inspect prebuilt **SOAFEE Integration Lab QEMU ARMv8** artifacts (or use a ~$1 ephemeral cloud VM for one afternoon).
4. **QEMU TCG Timing Honesty (Module 1.2):** QEMU ARM64 TCG is 10–30× slower than native and introduces translation jitter. Use TCG-tolerant periods/hazards (e.g., **20–50 ms periodic loops**, **5–10 ms synthetic spinlock hazards**), use software/tracepoint `perf` events (`-e cpu-clock`, `-e task-clock`, `context-switches`) since TCG has no real hardware PMU overflow IRQ, and avoid `function_graph` on hot high-frequency paths.
5. **QEMU-First Hardware Discipline (RPi 4B Held in Reserve):** Complete QEMU prototypes through Track 1 first before touching physical boards. *(Owned Raspberry Pi 4B 4 GB is held in reserve for optional real-silicon tests after QEMU labs.)*
6. **Verify Benchmarks & AI Code:** Audit every timing harness against `clock_getres`, `cyclictest`, preemption, compiler barriers, and sanitizers.

---

## 3. Detailed Module-by-Module Curriculum

Every unit follows the **3-step rhythm** (with **incremental, minimal labs** before adding multi-variable complexity):
1. **Mental Model & Theory** (concise, optional surgical Cloud Anchor)
2. **Runnable Lab + Fault Injection** (normal behavior vs. broken/stressed edge case)
3. **Standards, Kernel/HW Deep Dive & Structured Codebase Reading Drill** (using **Bootlin Elixir** `elixir.bootlin.com` + 3 concrete trace questions per drill)

*(Our Module 1.1–1.2 scratch labs parallel the concepts in Bootlin's Embedded Linux & Linux Kernel Driver training decks, which serve as our primary live reference.)*

---

### Module 1.0 — Foundations Bridge: Modern C++17, Systems Binaries, RT Memory & ARMv8-A Literacy
**Goal:** Close the rusty-C++ gap incrementally, build binary/ELF/`strace`/native-`gdb` fluency before touching cross-compilers or kernels, master deterministic RT memory & atomics, and build ARMv8-A hardware literacy.
**Estimated Effort:** ~25–30 hrs (2.5–3 weeks)

- **Unit 1.0.1 — Modern C++17 Everyday Systems Idioms, CMake & Strict Compiler Discipline**
  - *Concepts:* The practical C++17 subset you actually see in automotive codebases (skip template metaprogramming): fixed-width types (`<cstdint>`), `enum class`, `constexpr`, `std::array`, RAII resource/FD/lock guards, `std::unique_ptr`, move semantics, `noexcept`, `extern "C"` ABI boundaries. CMake + Ninja basics, `-Wall -Wextra -Wconversion -Werror`, and runtime sanitizers (**ASan + UBSan**).
  - *Lab:* Create a minimal CMake + Ninja scratch template in `~/automotive-labs/mod1_0`. Write a tiny RAII file-descriptor wrapper + sensor frame parser, then deliberately inject 3 classic systems bugs (implicit narrowing conversion, signed integer overflow, use-after-free) and verify `-Werror` + ASan + UBSan catch each one.
  - *Standards Bridge:* Why **MISRA C++:2023** targets C++17 (ISO/IEC 14882:2017) and its core discipline (explicit conversions, ownership clarity, no UB).

- **Unit 1.0.2 — ELF Binaries, Linking, Syscalls (`strace`) & Native `gdb` Fluency**
  - *Concepts:* Preprocessing → Compiling → Assembling → Linking; **ELF sections** (`.text`, `.rodata`, `.data`, `.bss`, stack vs. heap), static vs. dynamic linking, symbol tables & C++ name mangling (`readelf`, `nm`, `objdump -d`, `size`, `ldd`); crossing the EL0→EL1 syscall boundary (`strace`); native **`gdb`** workflow (breakpoints, watchpoints, `bt`, `info locals`, `info registers`, core dumps).
  - *Lab:* Inspect your Unit 1.0.1 binary with `readelf -S`, `nm -C`, `size`, and `objdump`; trace its syscalls (`openat`, `read`, `write`, `clock_nanosleep`) with `strace`; trigger a deliberate crash (null deref / stack smash) and diagnose it in native `gdb` before ever attempting remote QEMU debugging.
  - *Why This Matters:* Every cross-compilation error, Yocto sysroot failure, and kernel oops `addr2line` trace relies on this exact mental model.

- **Unit 1.0.3 — Deterministic Memory, Layout, `mlockall` & `gtest` Verification**
  - *Concepts:* Struct alignment/padding (`alignas`, `offsetof`), stack vs. heap determinism, heap fragmentation, virtual memory & minor vs. major page faults, `mlockall(MCL_CURRENT | MCL_FUTURE)` + stack pre-faulting, fixed-size static object pools, avoiding hidden heap allocations (`std::function`, growing `std::vector`). Adding **`gtest`/`gmock`** to your CMake build.
  - *Lab (WSL2-Safe):* Run with `sudo` (`CAP_IPC_LOCK`/`CAP_SYS_NICE`):
    1. Compare unprefaulted anonymous buffers vs. `mlockall` + pre-faulted stack and verify minor page faults (`getrusage().ru_minflt`) drop to **0** inside the hot loop.
    2. Safely trigger deterministic **major** page faults (`ru_majflt`) via a file-backed `mmap()` + `posix_fadvise(..., POSIX_FADV_DONTNEED)` (avoiding any WSL2 OOM-killer risk!) and observe the latency spike.
    3. Write `gtest` unit tests verifying your fixed-size static object pool never calls global `operator new` on the hot path.
  - *Cloud Anchor:* Why JVM/Go GC pauses and lazy demand-paging work for p95 web APIs, yet break deterministic braking/ADAS control loops.

- **Unit 1.0.4 — Concurrency, `std::atomic`, Lock-Free SPSC Queue & Static Analysis**
  - *Concepts:* CPU store buffers & out-of-order execution; C++17 memory model (`memory_order_relaxed`, `acquire`/`release`, `seq_cst`); cache-line false sharing (`alignas(64)`); bounded lock-free Single-Producer Single-Consumer (SPSC) ring buffers. Adding **TSan**, **`clang-tidy`**, and open-source **`cppcheck`** (noting its scope boundary vs. Cppcheck Premium's full MISRA C++:2023 matrix).
  - *Lab:* Implement a bounded, zero-allocation C++17 SPSC lock-free ring buffer (`std::atomic` acquire/release). Deliberately break it (plain non-atomic indices / `relaxed` ordering) to trigger **TSan** failure, fix it, pass `clang-tidy` + `cppcheck`, and benchmark packed vs. `alignas(64)` indices to *feel* false sharing.

- **Unit 1.0.5 — ARMv8-A & Automotive SoC Hardware Literacy (+ Mini-Unit 1.0.5a Bitmasking)**
  - *Concepts:* Exception levels (**EL0** apps, **EL1** OS kernel, **EL2** hypervisor, **EL3** Secure Monitor/TF-A); two-stage address translation (`VA → IPA → PA`); **MMU vs. SMMU/IOMMU** (why peripheral DMA bypasses the CPU MMU); **GICv3 / vGIC** interrupt routing; **DMA** & cache coherency; **MMIO** registers, bitfields, `volatile` vs. hardware barriers (`dsb`/`dmb`/`isb`). Breadth overview of board buses (UART, I2C, SPI, MDIO, eMMC/UFS, CSI/DSI). *(PCIe BAR/BDF/MSI-X primer lives in Module 1.4 right before VFIO/SR-IOV.)*
  - *Lab:* Completed **Mini-Unit 1.0.5a** (essential C/C++ bitmasking, set/clear/toggle/extract drills). *(Userspace `Pl011Regs` register simulator skipped as redundant after 1.0.5a; real kernel `readl`/`writel` MMIO covered directly in Module 1.2.)*
  - *Structured Codebase Reading Drill (Bootlin Elixir):* Inspect `drivers/tty/serial/amba-pl011.h` + `pl011_read()`/`pl011_write()` in `drivers/tty/serial/amba-pl011.c`. Answer 3 trace questions: (1) How are register offsets mapped to `readl`/`writel`? (2) How does the driver handle 16-bit vs. 32-bit access? (3) Where are memory barriers enforced?

- **Module 1.0 Gate (Challenge Before Moving On):**
  1. Explain without notes why `volatile` does *not* provide thread safety in C++17, yet *is* mandatory for MMIO registers.
  2. Use `readelf`/`nm`/`gdb` to diagnose a broken binary or symbol/ABI mismatch I give you.
  3. Fix a broken lock-free SPSC queue so it passes TSan + ASan + `-Werror` + `clang-tidy`.
  4. Trace on paper how rogue peripheral DMA overwrites another OS's RAM when an SMMU is absent or misconfigured.

---

### Module 1.1 — Boot Chain, Secure Boot, Device Tree & Embedded Linux Build Systems
**Goal:** Build and boot your own ARM64 Linux + U-Boot stack on QEMU, master Device Trees and kernel vs. userspace remote debugging, understand Secure Boot/FIT verification, and gain targeted Yocto LTS literacy without falling into a 16 GB RAM build pit.
**Estimated Effort:** ~35–45 hrs (3–4 weeks)

- **Unit 1.1.1 — Cross-Compilation, Buildroot `2025.02 LTS` & First QEMU ARM64 Boot**
  - *Concepts:* Native vs. cross-compilation (`aarch64-linux-gnu-`), sysroots, glibc vs. musl, rootfs formats (`initramfs`, `ext4`, `squashfs`), BusyBox init. Why Buildroot is our fast daily driver.
  - *Lab:*
    1. Configure & build **Buildroot `2025.02 LTS`** (`qemu_aarch64_virt_defconfig`) inside `~/automotive-labs/buildroot`, pre-enabling target tools we'll need for Module 1.2 (`gdbserver`, `trace-cmd`, `perf`, `stress-ng`, `rt-tests`) and kernel debug/ftrace configs (`CONFIG_DEBUG_INFO`, `CONFIG_FTRACE`, `CONFIG_FUNCTION_GRAPH_TRACER`, `CONFIG_PREEMPT_TRACER`, `CONFIG_IRQSOFF_TRACER`).
    2. Boot with `qemu-system-aarch64 -M virt -cpu cortex-a57 -nographic` and log kernel `dmesg` → userspace init timings.
    3. Cross-compile a small C++17 binary and verify its architecture with `file`/`readelf -h` before running it inside QEMU.

- **Unit 1.1.2 — ARMv8 Reset-to-Userspace Boot Chain, Standalone U-Boot & Secure Boot (FIT)**
  - *Concepts:* Immutable **Boot ROM** → **TF-A** (BL1/BL2/BL31 at EL3, PSCI power states) → **U-Boot / UEFI** (EL2/EL1) → **Hypervisor (EL2) or Linux Kernel (EL1)** + **DTB** + rootfs. Note that Buildroot's `qemu_aarch64_virt_defconfig` skips U-Boot via QEMU `-kernel`, so we add U-Boot explicitly to *feel* the real bootloader handoff! Verified Boot with **FIT (Flattened Image Tree)** images, RSA/ECDSA signatures, anti-rollback monotonic counters, and HSM/OTP key storage (upgrading Mod 9 concepts to real boot artifacts).
  - *Lab:*
    1. Build standalone **U-Boot `qemu_arm64_defconfig`** (~2 min compile!), boot it as `-bios u-boot.bin` in QEMU, interrupt the prompt, and run `bdinfo`, `fdt print`, and `booti` to load your Buildroot kernel `Image` + DTB—capturing full bootloader → kernel → userspace timestamps.
    2. Write and inspect a U-Boot **FIT `.its`** descriptor (kernel + DTB + hash/signature nodes) with `mkimage` and trace why signing the DTB alongside the kernel is mandatory.
  - *Standards Bridge:* **ISO/SAE 21434** Secure Boot threat model (unlocked U-Boot CLI, unsigned DTB injection, rollback attacks).
  - *Structured Codebase Reading Drill:* Read U-Boot's `common/image-fit-sig.c` (`fit_image_verify_required_sigs`). Answer 3 trace questions: (1) How are required keys selected from the control FDT? (2) What happens if a signature node is stripped? (3) Where is the hash verified before signature check?

- **Unit 1.1.3 — Device Tree (DTS/DTB) Hacking, Custom Package & Kernel vs. Userspace GDB**
  - *Concepts:* Why ARM embedded Linux uses Device Trees instead of ACPI; DTS syntax (`compatible`, `reg`, `interrupts`, `reserved-memory`, phandles); `dtc`; `/proc/device-tree`. Crucial debugging distinction: **QEMU `-s -S` stub** debugs early boot / kernel (`vmlinux` with `nokaslr`), whereas **`gdbserver`** inside the guest over forwarded TCP debugs hanging userspace binaries!
  - *Lab:*
    1. Dump QEMU's exact runtime DTB (`-machine dumpdtb=virt.dtb` using the *exact* `-m`/`-smp`/`-append` flags you boot with—noting the `-dtb` static-override footgun!), decompile with `dtc`, locate PL011 UART, GICv3, and `virtio-mmio`, add a custom `compatible = "auto,mock-sensor"` node (plus a small `reserved-memory` region for Module 1.2), recompile, boot, and verify under `/proc/device-tree`.
    2. Package your C++17 daemon into the Buildroot overlay so it auto-starts at boot.
    3. Practice **both** debug paths: (a) attach `gdb-multiarch` to QEMU `-s -S` on `vmlinux` (`nokaslr`) to hit `start_kernel`, and (b) attach `gdb-multiarch` to `gdbserver` over TCP to diagnose a deliberately deadlocked userspace init daemon.

- **Unit 1.1.4 — Yocto LTS (`5.0 Scarthgap` / `6.0 Wrynose`) — Scoped 16 GB-Safe Workflow**
  - *Concepts:* Why production automotive BSPs use Yocto over Buildroot (layered BSP/middleware ecosystems like `meta-rauc`/`meta-iceoryx2`, SBOM/CVE tracking, reproducible SDKs, LTS cadence). BitBake layers (`bblayers.conf`), `local.conf`, `.bb`/`.bbappend`, task graph (`do_fetch` → `do_configure` → `do_compile` → `do_install` → `do_package`), `devtool`.
  - *Lab (16 GB RAM Guardrailed):*
    - *Path A (if `>= 80 GB` free disk in WSL2):* Configure `SSTATE_MIRRORS` + `BB_HASHSERVE_UPSTREAM`, `INHERIT += "rm_work"`, capped `BB_NUMBER_THREADS`/`PARALLEL_MAKE`, and `core-image-minimal` (**SysVinit**, not `systemd`). Author **one custom `.bb` recipe** compiling your C++17 daemon, deliberately break a dependency/install path, diagnose it from `log.do_compile`/`log.do_install`, and fix it.
    - *Path B (if disk is tight):* Run BitBake recipe parse + `devtool` workflow locally without a full image build, and inspect prebuilt **SOAFEE Integration Lab QEMU ARMv8** artifacts to examine a production automotive image layout.
  - *Structured Codebase Reading Drill:* Read a real `.bb` recipe from `meta-openembedded` + an ARM64 board `.dts` and trace dependencies (`DEPENDS` vs `RDEPENDS`), install paths, and init integration.

- **Module 1.1 Gate (Challenge Before Moving On):**
  1. Whiteboard the full ARMv8 Secure Boot handoff (EL3 → EL2 → EL1), including FIT signature checks and rollback prevention.
  2. Explain clearly when to use QEMU `-s -S` vs. `gdbserver`, and why `-dtb` breaks if QEMU RAM/SMP flags change.
  3. Diagnose a broken BitBake recipe log or missing `/proc/device-tree` node I hand you.

---

### Module 1.2 — Embedded Linux Kernel Internals, Drivers & Real-Time Determinism (`PREEMPT_RT`)
**Goal:** Write a real out-of-tree Linux platform/char driver bound to your Device Tree, master interrupts/locking/`PREEMPT_RT`, close the Module 6 RTA gap, and diagnose real kernel tail-latency spikes using `ftrace`, `perf`, `cyclictest`, and oops decoding.
**Estimated Effort:** ~40–48 hrs (3.5–4 weeks)

- **Unit 1.2.1 — Out-of-Tree Platform/Char Driver & Device Tree Binding**
  - *Concepts:* Kernel-space rules (8–16 KB stack, no FP, no libc, `pr_info`), Kbuild out-of-tree Makefiles (`KDIR=`), `module_init`/`module_exit`, `platform_driver` + `of_match_table` matching your Unit 1.1.3 `"auto,mock-sensor"` node, `miscdevice`/`cdev`, `file_operations` (`open`, `read`, `write`, `ioctl`), safe `copy_to_user`/`copy_from_user`.
  - *Lab:* Build and `insmod` an out-of-tree ARM64 platform/char driver against your Buildroot kernel tree. Verify `probe()` fires automatically from your custom DT node, exposes `/dev/mock_sensor`, and responds to `read`/`ioctl` from a C++17 userspace client inside QEMU.
  - *Structured Codebase Reading Drill (Bootlin Elixir):* Read `drivers/watchdog/sbsa_gwdt.c` (~350 lines) or `drivers/gpio/gpio-pl061.c`. Answer 3 trace questions: (1) How does `of_match_table` trigger `probe()`? (2) How are errors rolled back via `devm_*`? (3) How does it interact with MMIO/IRQs?

- **Unit 1.2.2 — MMIO, Interrupts (Top/Bottom Halves), Wait Queues & DMA Coherency**
  - *Concepts:* `ioremap`/`memremap`, `readl`/`writel` ordering barriers; hard IRQ (atomic context—cannot sleep!) vs. softirq vs. **threaded IRQ** (`request_threaded_irq`); wait queues (`wait_event_interruptible`/`wake_up_interruptible`); **DMA** (`dma_alloc_coherent` vs. `dma_map_single` streaming API & explicit cache clean/invalidate). High-level breadth of **DRM/vGPU** cockpit display/GPU architecture.
  - *Lab (Honest QEMU Virtual Hardware Design):* Since our dummy DT node has no real DMA engine or hardware IRQ pin:
    1. Map our Unit 1.1.3 `reserved-memory` region with `memremap`/`ioremap` to practice real mapped register/buffer access.
    2. Use a kernel `hrtimer` (at a TCG-friendly **20 ms / 50 Hz** rate) + wait-queue wakeup path feeding a kernel ring buffer to model an IRQ-driven sensor producing timestamped events for `/dev/mock_sensor`.
    3. Trace a real upstream `request_threaded_irq` + `dma_alloc_coherent` call path via Bootlin Elixir to cement the hardware API.

- **Unit 1.2.3 — Kernel Locking, `PREEMPT_RT` & Module 6 RTA Blocking Bridge**
  - *Concepts:* `spinlock_t` vs. `mutex` vs. `raw_spinlock_t` vs. `rt_mutex` vs. **RCU**. Why vanilla Linux suffers tail-latency spikes (spinlocks disabling preemption, hard IRQs preempting RT tasks, unpinned IRQs). How mainlined **`PREEMPT_RT`** turns standard `spinlock_t` into priority-inheriting sleeping `rt_mutex` and runs IRQs as schedulable threads (`irq/...`), while leaving `raw_spinlock_t` non-preemptible.
  - *Lab A (Module 6 RTA Bridge — 45 min):* Write a compact C++/Python fixed-point **Response Time Analysis (RTA)** solver incorporating blocking time $B_i$ (e.g., spinlock/mutex hold time) and verify exactly how a 5 ms blocking hazard causes a high-priority task to miss its deadline even below 69% utilization.
  - *Lab B (Kernel Locking Hazard):* Inject a deliberate **5–10 ms** spinlock `udelay` contention hazard into `/dev/mock_sensor` (large enough to stand out unmistakably above QEMU TCG noise), observe the wakeup delay in userspace, then refactor locking/threading to eliminate it. *(Optionally toggle `CONFIG_PREEMPT_RT` in Buildroot kernel config to observe sleeping-spinlock behavior directly.)*
  - *Structured Codebase Reading Drill:* Read `Documentation/locking/rt-mutex-design.rst` (clearer and far more productive than diving cold into raw `rtmutex.c`). Answer 3 trace questions on PI chain propagation and lock-stealing.

- **Unit 1.2.4 — Kernel Observability & Crash Forensics (`ftrace`, `perf`, Oops Decoding)**
  - *Concepts:* **`trace-cmd` / `ftrace`** (`sched_switch`, `irq_handler_entry`, `preemptoff`/`irqsoff`, selective `function_graph`); **`perf`** software/tracepoint profiling under QEMU TCG (`perf record -e cpu-clock` / `task-clock`, `perf stat -e context-switches,cpu-migrations,page-faults`); decoding kernel oops / panic stack traces with `aarch64-linux-gnu-addr2line` & `gdb-multiarch`. Conceptual bridge to hardware **JTAG/TRACE32** (halting deadlocked cores when serial consoles freeze).
  - *Lab:*
    1. Inside QEMU ARM64, capture a `trace-cmd record -e sched_switch -e irq_handler_entry` trace while triggering your driver's latency hazard; pinpoint the exact offending kernel thread and lock/delay window.
    2. Run `perf stat` and `perf record -e task-clock -g` inside QEMU to inspect context switches and call-graph hotspots.
    3. Trigger a deliberate null-pointer oops in a throwaway test module and resolve the exact crash file + line number using `aarch64-linux-gnu-addr2line` on `vmlinux`/`.ko`.

- **Unit 1.2.5 — Rigorous RT Benchmarking (`cyclictest` + Custom Harness Under Stress)**
  - *Concepts:* Building honest RT benchmarks (`CLOCK_MONOTONIC`, checking `clock_getres`, `mlockall`, `sched_setaffinity`, `SCHED_FIFO`, zero printf/allocations inside the timed loop) and validating your custom harness against industry ground-truth **`cyclictest` (`rt-tests`)**.
  - *Lab:*
    1. Run `cyclictest` inside QEMU (idle vs. `stress-ng` CPU/VM/IO load) to establish baseline TCG noise floor.
    2. Run your own C++17 `SCHED_FIFO` + `mlockall` latency harness against `/dev/mock_sensor` under idle vs. `stress-ng` + injected hazard, collecting **min, p50, p99, p99.9, max** via a `pytest` runner and producing a 10-line `ftrace` root-cause write-up of the worst outlier.

- **Module 1.2 Gate (Challenge Before Moving On):**
  1. Given a QEMU VM with an injected mystery latency spike, capture an `ftrace` trace and pinpoint the exact offending thread, IRQ, or lock holder.
  2. Explain why calling `kmalloc(..., GFP_KERNEL)` or `mutex_lock()` inside a hard IRQ crashes/deadlocks the kernel, and what `PREEMPT_RT` changes vs. keeps non-preemptible (`raw_spinlock_t`).
  3. Audit a flawed latency benchmark I hand you and identify at least 3 measurement bugs.

---

### Module 1.3 — QNX Neutrino 8.0 Microkernel RTOS & SMP Mechanics
**Goal:** Contrast monolithic Linux directly against an automotive microkernel RTOS (QNX Neutrino 8.0), build a userspace QNX resource manager and POSIX SMP workload, and diagnose contention in Momentics SMP traces.
**Estimated Effort:** ~20–25 hrs (2 weeks)

- **Unit 1.3.1 — Microkernel Architecture, Synchronous IPC & Fault Containment**
  - *Concepts:* Monolithic Linux (drivers in EL1 kernel space; one null deref panics the OS) vs. **QNX Neutrino 8.0 microkernel** (only scheduling, IPC, interrupts, and signals in the tiny kernel; drivers, filesystems, and TCP/IP run as isolated user processes). Synchronous message passing (`MsgSend`/`MsgReceive`/`MsgReply`) with automatic priority inheritance across IPC; restarting a crashed driver without rebooting the OS. Brief contrast with MCU-class RTOSes (**FreeRTOS, Zephyr, SafeRTOS**: flat address space, KB/MB RAM, no MMU/POSIX process isolation).
  - *Cloud Anchor:* Microservices inside a single OS—except IPC is synchronous, deterministic, priority-inheriting kernel message passing instead of HTTP/gRPC.

- **Unit 1.3.2 — QNX SDP 8.0 Setup (With WSL2 `/dev/kvm`), Target Bring-Up & POSIX Portability**
  - *Concepts:* Enabling WSL2 `nestedVirtualization=true` (`/dev/kvm`) so x86_64 QNX QEMU runs fast; QNX Everywhere free non-commercial license; `qcc`/`q++` cross-compilation; QNX vs. Linux POSIX quirks (`-D_QNX_SOURCE`, `<time.h>`, `ThreadCtl(_NTO_TCTL_RUNMASK)` vs. `sched_setaffinity`).
  - *Lab:*
    1. Activate free `myQNX` QNX Everywhere license; verify `/dev/kvm` in WSL2; boot QNX 8.0 x86_64 QSTI (`procnto-smp-instr`) in QEMU with `virtio-net-pci`.
    2. Build and deploy (`scp -P 2222`) a C++17 POSIX multi-threaded producer-consumer workload (`SCHED_FIFO`) pinned to specific SMP cores (`ThreadCtl` runmask) and verify live via `pidin threads`. *(Separate open-source utility port skipped as redundant once `qnx_smp_lab.cpp` covered QNX POSIX/header quirks.)*

- **Unit 1.3.3 — QNX Resource Managers, Fault Containment & Momentics / `traceprinter` SMP Tracing**
  - *Concepts:* How QNX builds `/dev/...` drivers purely in userspace via **Resource Managers** (`dispatch_create`, `resmgr_attach`, `iofunc_*`, `MsgReply`)—direct apples-to-apples comparison with your Module 1.2 Linux char driver. Instrumented kernel (`procnto-smp-instr`) + `tracelogger` `.kev` capture → **Momentics System Profiler standalone on Windows 11** (importing `.kev` into a General `traces` project, zero Win11 SDP duplication) + WSL2 CLI **`traceprinter`** for tight annotated slices.
  - *Lab:*
    1. Build a minimal QNX userspace resource manager (`qnx_mock_sensor.c`) exposing `/dev/mock_sensor`. Deliberately crash/kill the driver process (`kill -SEGV`) and observe the OS stays completely alive and respawns cleanly (directly contrasting with your Module 1.2 Linux kernel oops!).
    2. Capture SMP `.kev` traces via `tracelogger` (`qnx_smp.kev` + `one_cat.kev`), inspect per-CPU pinning & cross-core wakeup (`Ready CPU 1 → Running CPU 2`) in Momentics on Windows 11, and dissect one full `MSG_SENDV → SND_MESSAGE → THRUNNING → REC_MESSAGE → MSG_REPLYV → REPLY_MESSAGE` IPC chain via `traceprinter`. *(Extra SSH `pytest` wrapper skipped here—already practiced in Unit 1.2.5 and covered again in Unit 1.4.4.)*
  - *Structured Codebase Reading Drill:* Map QNX's resource manager path (`resmgr_attach`, `io_funcs.read`, `MsgReply`) directly against Module 1.2's Linux `file_operations` path (`misc_register`/`platform_driver`, `file_operations.read`, `copy_to_user`).

- **Module 1.3 Gate (Challenge Before Moving On):**
  1. Walk through the exact cost and blast radius of `read("/dev/mock_sensor")` in Linux vs. QNX (syscalls, context switches, address-space crossings, crash impact).
  2. Read an SMP trace and pinpoint a priority inversion, IPC stall, or core-migration bottleneck.

---

### Module 1.4 — Type-1 Hypervisors, VirtIO, SMMU & Mixed-Criticality Isolation
**Goal:** Master how a single automotive SoC runs mixed-criticality workloads (ASIL cluster/ADAS + QM infotainment) with Freedom from Interference (FFI), read real VirtIO ring code, and empirically verify multi-domain fault containment.
**Estimated Effort:** ~25–30 hrs (2–3 weeks)

- **Unit 1.4.1 — ARMv8 EL2 Hypervisor Internals & The Four FFI Isolation Pillars**
  - *Concepts:* Moving from Module 4 FFI theory to silicon enforcement:
    1. **CPU Partitioning:** static vCPU-to-pCPU pinning vs. shared scheduling (plus L2/L3 cache & memory-bandwidth interference as the 5th hidden channel).
    2. **Memory Isolation:** ARMv8 **Stage-2 page tables** (`VA → IPA → PA`) controlled exclusively by EL2.
    3. **Interrupt Virtualization:** **GICv3 / vGIC** trapping & injecting virtual IRQs directly into guest VMs.
    4. **DMA Containment:** **SMMU / IOMMU** translating peripheral bus addresses so a compromised QM guest cannot program DMA into ASIL RAM.
  - *Production Stack Comparison:* **QNX Hypervisor 8.0** (microkernel-based, SMMU manager service, Safety variant with **Design Safe State** transitions for ISO 26262) vs. **Xen** (Dom0 control domain + Android/Yocto/FreeRTOS DomUs) vs. **KVM/QEMU** (Linux-native + VFIO/vGPU).

- **Unit 1.4.2 — PCIe Essentials, VirtIO Virtqueues vs. Passthrough (VFIO/SR-IOV)**
  - *Concepts:* **15-min PCIe primer** (BDF addressing, BARs for MMIO discovery, MSI/MSI-X interrupts) so passthrough makes concrete sense. Comparing **VFIO + IOMMU/SMMU + PCIe SR-IOV** virtual functions (near-native latency, dedicated slice) against para-virtualized **VirtIO** (`virtio-net`, `virtio-blk`, `virtio-gpu`, shared-memory **virtqueues** + doorbells/VM-exits for safe multi-guest device sharing).
  - *Structured Codebase Reading Drill (Bootlin Elixir):* Read Linux's `drivers/virtio/virtio_ring.c` (`virtqueue_add_split` and `virtqueue_kick`). Answer 3 trace questions: (1) How are descriptors linked in the descriptor table and published to the available ring? (2) Where are memory barriers placed before notifying the host? (3) How does `virtqueue_kick` minimize expensive VM-exits?

- **Unit 1.4.3 — Hands-On Multi-Domain Isolation & Fault Containment Lab**
  - *Lab Part A (Performance & Fault Containment — Fast x86_64 QEMU-KVM via WSL2 `/dev/kvm`):*
    1. Launch **two isolated x86_64 QEMU-KVM (L2) guest domains** (512 MB RAM each—easily fits 16 GB host) connected via pure-userspace `virtio-net` (`-netdev socket`, zero TAP/root friction) + optional `ivshmem-plain` shared memory.
    2. **Domain A (Safety/RT Partition):** Runs your periodic `SCHED_FIFO` + `mlockall` control loop logging wakeup jitter.
    3. **Domain B (QM/Infotainment Partition):** Runs `stress-ng` (CPU, RAM, disk I/O flood) and deliberate userspace/kernel crashes.
    4. Compare Domain A's **p50, p99, p99.9, max** latency under (a) shared unpinned host CPUs vs. (b) disjoint `taskset`-pinned CPUs—empirically proving containment while documenting residual shared-cache/memory-bus + host-hypervisor noise caveats.
  - *Lab Part B (ARM64 EL2 Architectural Inspection — QEMU ARM64 TCG):*
    - Boot a single ARM64 QEMU guest with `-M virt,virtualization=on,gic-version=3` and verify EL2 entry & vGIC initialization in `dmesg` (strictly functional/architectural inspection—no L3 nesting or TCG latency benchmarks).

- **Unit 1.4.4 — Track 1 Synthesis Checkpoint (Engineering-Only Capstone A)**
  - *No portfolio fluff—strictly engineering proof:*
    1. Automated `pytest` harness producing idle vs. stressed Domain A latency percentiles under Domain B stress/crashes.
    2. Attached `ftrace` / `perf` (Linux) or Momentics (QNX) trace proving fault containment.
    3. Compact **FMEA Table** (4–5 concrete failure modes: QM OOM/panic, rogue DMA overwrite, unpinned IRQ storm, clock drift/starvation → detection + hardware/OS containment control + Design Safe State), plus a 5-minute conceptual contrast with **FTA** (top-down fault tree) and **STPA** (control-action hazard analysis).
    4. Mentor "Staff-Level Design Review Defense": adversarial questioning on your FFI architecture, FMEA controls, and benchmark validity.

- **Module 1.4 Gate (Challenge Before Moving On):**
  1. Trace a single packet or block read end-to-end across VirtIO (guest virtqueue → barrier → doorbell/VM-exit → host backend → vGIC virtual IRQ injection).
  2. Explain why Stage-2 MMU isolation alone fails ISO 26262 FFI without an SMMU and temporal/bandwidth controls.
  3. Defend your FMEA table and latency methodology under adversarial questioning.

---

### Cross-Track Finale (Deferred Until After Track 2): Hardened A/B Boot & Watchdog OTA Lifecycle
**Goal:** Deferred until after Track 2 so the OS/boot/watchdog foundation integrates directly with Track 2 middleware (SOME/IP + `iceoryx2`) as one cohesive cross-track verification drill (~10–12 hrs): Dual A/B rootfs partitions, U-Boot persistent `boot-attempts` fallback counter (3 strikes → rollback), hardware watchdog armed before kernel start, signed bundles (**RAUC 1.15.2+** or **SWUpdate ≥2026.05.2** with `CONFIG_SIGNED_IMAGES=y`), health-gated `mark-good`, Uptane downgrade-replay analysis, and a lightweight Git-native **ASPICE 4.0** traceability matrix.

---

## 4. Standards & Safety Literacy Integration (25% Budget)

| Standard / Method | Where You Practice It | Concrete Engineering Takeaway |
|---|---|---|
| **MISRA C++:2023** | Module 1.0 (`clang-tidy`, `cppcheck`, `-Werror`) | Predictable C++17 subset, zero-alloc hot paths, no UB or narrowing conversions. |
| **ISO/SAE 21434** | Module 1.1 (Secure Boot, FIT signing) & Cross-Track Finale (OTA) | Chain of trust, anti-rollback, basic STRIDE threat modeling on boot/update interfaces. |
| **ISO 26262 (FFI)** | Module 1.2 (`PREEMPT_RT`/locking), 1.3 (QNX), 1.4 (Hypervisors) | Spatial + temporal + DMA isolation, watchdogs, Design Safe State, compact FMEA (+ FTA/STPA contrast). |
| **ASPICE 4.0** | Cross-Track Finale (Traceability matrix) | Bidirectional links: Requirement → Design → Code → Verification "information items" (test logs). |

---

## 5. Explicitly Deferred / Out of Scope (0% Effort Now)

- Commercial AUTOSAR ARXML configurator GUIs, Classic AUTOSAR BSW (`COM`/`Diag`/`NVM`), TriCore/AURIX MCUs, and HSM firmware internals.
- Compiling full AOSP or Android graphics/camera/audio HAL internals.
- Commercial debug probes/analyzers (Lauterbach TRACE32, Vector CANoe) and commercial MISRA/QAC suites.
- Formal schedulability proofs, Ada/SPARK formal methods, PCB/schematic/ASIC physics, and memorizing ISO clause numbers.
- Hands-on Rust / Rust-for-Linux (explicitly deferred to Track 2 with `iceoryx2`).
- **Queued Side-Track (Post-Module 1.4 / Gate Prep):** Standalone raw kernel/RTOS trace-reading drills (`trace-cmd`/`ftrace`, `perf`, Oops, and Momentics/`traceprinter` slices without guided annotations).

---

## 6. Authoritative References (Live Docs First, Books for Intuition)

- **Live Training & Official Docs (Primary for exact commands/APIs):**
  - Bootlin Embedded Linux & Linux Kernel Driver Slides + QEMU Labs (`bootlin.com/doc/training/`) & **Bootlin Elixir** (`elixir.bootlin.com`)
  - Buildroot Manual (`2025.02 LTS`) & Yocto Project Docs (`5.0 Scarthgap LTS` / `6.0 Wrynose LTS`)
  - QNX Everywhere Portal, SDP 8.0 Quick Start & Hypervisor User's Guide (`qnx.software`)
  - Arm Learning Paths: ARMv8 Architecture & Virtualization (`learn.arm.com`)
  - Linux Kernel Documentation (`Documentation/trace/ftrace.rst`, `Documentation/locking/rt-mutex-design.rst`, `Documentation/devicetree/`)
- **Classic Books (Mental models & architecture intuition only—not exact modern APIs):**
  - *Mastering Embedded Linux Programming* — Chris Simmonds
  - *Linux Kernel Development* — Robert Love
  - *Linux Device Drivers* — Corbet, Rubini, Kroah-Hartman
  - *Systems Performance* — Brendan Gregg
