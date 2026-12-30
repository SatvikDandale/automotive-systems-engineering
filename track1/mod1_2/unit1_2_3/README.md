# Unit 1.2.3 — Kernel Locking, `PREEMPT_RT` & Module 6 RTA Blocking-Time Bridge

> **Track:** Track 1 · **Module:** 1.2 (Linux Kernel Internals, Drivers & `PREEMPT_RT`)
> **Goal:** Bridge userspace C++17 `std::mutex`/`std::lock_guard` (deferred from Unit 1.0.4) to Linux kernel synchronization (`spinlock_t`, `mutex`, `rt_mutex`, `raw_spinlock_t`, RCU), understand what mainlined **`PREEMPT_RT`** actually changes, close your **Module 6 RTA fixed-point lab gap**, and *feel* a real 8 ms kernel spinlock latency hazard in `/dev/mock_sensor`.
> **Files in this directory:**
> - [README.md](./README.md) — Theory, Data Structures First, DRIVE OS mapping, Labs A–C & code read
> - [mutex_bridge.cpp](./mutex_bridge.cpp) — Mode 1: Quick C++17 `std::mutex` + `std::lock_guard` warm-up (WSL2 host)
> - [rta_check.cpp](./rta_check.cpp) — Mode 2 (`TODO`): Module 6 fixed-point RTA solver with blocking $B_i$ (WSL2 host)
> - [Makefile](./Makefile) — ARM64 Kbuild Makefile for the 1.2.3 upgraded `/dev/mock_sensor`
> - [mock_sensor_uapi.h](./mock_sensor_uapi.h) — Adds `MOCK_SENSOR_IOC_SPINLOCK_HAZARD` & `MOCK_SENSOR_IOC_SAFE_WORK`
> - [mock_sensor.c](./mock_sensor.c) — Upgraded driver with injectable 8 ms spinlock hazard + fixed mutex path
> - [CMakeLists.txt](./CMakeLists.txt) & [hazard_trigger.cpp](./hazard_trigger.cpp) — ARM64 noisy-neighbor trigger client

---

## 1. Mental Model & Theory

### 1.1 Userspace Warm-Up: `std::mutex` & `std::lock_guard` *(Deferred from Unit 1.0.4)*
Remember in Unit 1.0.4 when two threads ran `counter = counter + 1` on a `std::atomic` and lost updates because read-modify-write wasn't one indivisible step? When you must protect a **multi-step critical section** (like pushing to a non-lock-free queue or updating two related fields together), you use a **mutex**:
- **`std::mutex mtx;`** — mutual exclusion lock; if Thread B calls `mtx.lock()` while Thread A holds it, the OS puts Thread B to **sleep** (futex syscall on Linux) until Thread A unlocks.
- **`std::lock_guard<std::mutex> lk(mtx);`** — RAII wrapper (just like `ScopedFd`!): locks `mtx` in the constructor and **guarantees `mtx.unlock()` in the destructor** when the scope exits—even on early `return` or exception. Never call raw `.lock()`/`.unlock()` manually!

### 1.2 Linux Kernel Locks (Know Every One!)
Inside EL1 kernel space, locking choices directly control **real-time worst-case latency**:

| Kernel Lock | Contention Behavior | Preemption / IRQs | Safe in Hard IRQ? | Use Case |
|---|---|---|---|---|
| `spinlock_t` | Busy-waits (vanilla); **sleeps w/ PI on `PREEMPT_RT`** | Disables preemption (vanilla); preemptible on `PREEMPT_RT` | Vanilla: Yes (`_irqsave`); `PREEMPT_RT`: threaded IRQ/softirq only (**NOT** true hard-IRQ!) | Short shared state between driver paths |
| `raw_spinlock_t` | **Always** busy-waits (even on `PREEMPT_RT`) | **Always** disables preemption / IRQs | Yes (`_irqsave`) | Tiny scheduler / IRQ-controller / hardware-atomic sections only |
| `struct mutex` | Sleeps (process context only) | Preemptible | **NEVER!** | Longer sleepable driver operations (I2C, config, memory alloc) |
| `struct rt_mutex` | Sleeps with **Priority Inheritance (PI)** | Preemptible | **NEVER!** | RT-safe sleeping lock preventing unbounded priority inversion |
| **RCU** (Read-Copy-Update) | Wait-free readers; writers copy, swap pointer, defer free | Readers never block writers | Readers yes | Read-mostly routing/config/policy tables |

### 1.3 What Mainlined `PREEMPT_RT` Actually Changes (Linux 6.12+)
Your Buildroot kernel is **Linux 6.12.27**, the exact LTS release where ARM64 **`CONFIG_PREEMPT_RT`** landed upstream! Under `PREEMPT_RT`:
1. **`spinlock_t` and `rwlock_t` become sleeping, priority-inheriting `rt_mutex`es:** A low-priority thread holding a normal `spinlock_t` can be preempted by a high-priority `SCHED_FIFO` task—and if the RT task needs that same lock, it boosts the holder's priority (Priority Inheritance) so the holder finishes fast and hands over the lock.
2. **Forced Threaded IRQs:** Almost all hardware interrupts run as schedulable kernel threads (`irq/<n>-...`), so you can set their priorities *below* your safety control loop!
3. **`raw_spinlock_t` stays truly non-preemptible:** Reserved strictly for microsecond-scale scheduler and GIC register updates.

### 1.4 Module 6 Bridge — Fixed-Point RTA with Blocking Time $B_i$
Recall from Module 6: even if total CPU utilization $U = \sum C_i / T_i$ is well below the Liu–Layland bound ($69.3\%$), a single non-preemptible critical section (blocking time $B_i$, such as a low-priority driver holding a spinlock for 8 ms) directly adds to a high-priority task's **Worst-Case Response Time ($R_i$)**:

$$R_i^{(k+1)} = C_i + B_i + \sum_{j \in hp(i)} \left\lceil \frac{R_i^{(k)}}{T_j} \right\rceil C_j$$

Start with $R_i^{(0)} = C_i + B_i$ and iterate until either:
- $R_i^{(k+1)} == R_i^{(k)}$ (converged! Schedulable iff $R_i \le D_i$), or
- $R_i^{(k+1)} > D_i$ (**deadline miss!**).

### 1.5 Data Structures First (Priority-Sorted Wait Queue & PI Lock Chain)
How does `rt_mutex` prevent Mars Pathfinder–style priority inversion in $O(\log N)$ time without scanning every thread?
- **Priority-Ordered Waiter Tree (`rb_root_cached` red-black tree):** Each `rt_mutex` keeps its blocked waiters sorted by **priority** (highest priority cached in `rb_leftmost` for $O(1)$ lookup!).
- **Each task (`task_struct`) also keeps a `pi_waiters` tree** of the highest-priority waiters across *every* lock it currently owns.
- **PI Chain Propagation:** If High-priority Task A blocks on Lock 1 (owned by Medium-priority Task B), and Task B is itself blocked on Lock 2 (owned by Low-priority Task C), `rt_mutex` walks the owner chain (`A → Lock 1 → B → Lock 2 → C`) and boosts **both B and C** to A's priority until the locks are released!

### 1.6 NVIDIA DRIVE OS Mapping
On **NVIDIA DRIVE OS (Orin / Thor)**, Linux `PREEMPT_RT` (with tuned `isolcpus` and threaded IRQs) handles high-throughput QM/perception workloads—**not** ASIL-D hard safety loops. Why? Because Linux has tens of millions of lines of code that cannot be ISO 26262 ASIL-D certified. Hard deterministic safety loops run on the **QNX Safety VM** (microkernel with native priority-inheriting IPC, Module 1.3) and on the chip's isolated **Functional Safety Island (FSI, ARM Cortex-R52 lockstep cores)**, which have zero Linux kernel spinlock interference.

---

## 2. Lab Plan

### Lab A — Quick C++17 `std::mutex` + `std::lock_guard` Warm-Up (Mode 1, WSL2 Host — 5 min)
In `~/automotive-labs/mod1_2/unit1_2_3/`:
1. Hand-type [mutex_bridge.cpp](./mutex_bridge.cpp).
2. Compile with strict flags + TSan and run:
   ```bash
   g++ -std=c++17 -Wall -Wextra -Wconversion -Werror -O1 -g -fsanitize=thread -pthread \
     mutex_bridge.cpp -o mutex_bridge
   setarch x86_64 -R ./mutex_bridge
   ```
   **Observe:** Exact `balance = 0` with zero TSan races—unlike raw `counter = counter + 1` in Unit 1.0.4!

### Lab B — Module 6 RTA Blocking-Time Solver (Mode 2 `TODO`, WSL2 Host — 25 min)
In `~/automotive-labs/mod1_2/unit1_2_3/`:
1. Hand-type [rta_check.cpp](./rta_check.cpp) and fill in the **2 `TODO` blanks** (the integer-microsecond ceiling interference term $\lceil R / T_j \rceil \cdot C_j$ and the update/convergence/deadline-miss check).
2. Compile and run:
   ```bash
   g++ -std=c++17 -Wall -Wextra -Wconversion -Werror -O2 rta_check.cpp -o rta_check
   ./rta_check
   ```
3. **Observe:** A 3-task system at only **60% CPU utilization** passes every deadline when $B_i = 0\text{ ms}$—then **misses Task 1's 10 ms deadline ($R_1 = 11\text{ ms} > 10\text{ ms}$)** the instant a lower-priority driver introduces $B_1 = B_2 = 8\text{ ms}$ of non-preemptible spinlock blocking!

### Lab C — Feel a Real 8 ms Kernel Spinlock Hazard Inside QEMU ARM64
1. In `~/automotive-labs/mod1_2/unit1_2_3/`, hand-type [Makefile](./Makefile), [mock_sensor_uapi.h](./mock_sensor_uapi.h), [mock_sensor.c](./mock_sensor.c), [CMakeLists.txt](./CMakeLists.txt), and [hazard_trigger.cpp](./hazard_trigger.cpp).
   - Notice `mock_sensor.c` uses **`mdelay(8)`** (busy-wait **8 ms** while holding `spin_lock_irqsave(&mdev->lock, flags)`)—we deliberately use `mdelay(8)` instead of `udelay(8000)` because ARM64's `MAX_UDELAY_MS` is 5 ms!
   - It also exposes `MOCK_SENSOR_IOC_SAFE_WORK`, which performs an **8 ms** sleepable delay (`msleep(8)`) protected by a separate `struct mutex` **without** holding the IRQ spinlock!
2. Cross-compile the driver and `hazard_trigger`:
   ```bash
   cd ~/automotive-labs/mod1_2/unit1_2_3
   PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin make
   file mock_sensor.ko

   cmake -B build-arm64 -G Ninja \
     -DCMAKE_TOOLCHAIN_FILE="$HOME/automotive-labs/buildroot/output/host/share/buildroot/toolchainfile.cmake"
   cmake --build build-arm64
   file build-arm64/hazard_trigger
   ```
3. **WSL2 Terminal 1 (serve `unit1_2_3` over HTTP):**
   ```bash
   cd ~/automotive-labs/mod1_2/unit1_2_3
   python3 -m http.server 8000
   ```
   *(If QEMU isn't already running, boot it in WSL2 Terminal 2 with the same `qemu-system-aarch64` command from Unit 1.2.2 Step C. Reuse your Unit 1.2.2 `sensor_cli` binary already inside QEMU—`struct mock_sample` is binary-compatible!)*
4. **Inside QEMU guest (log in as `root`):**
   ```sh
   # 1. Remove Unit 1.2.2's module if still loaded
   rmmod mock_sensor 2>/dev/null || true

   # 2. Bring up eth0 and pull fresh binaries
   ip addr show eth0 | grep -q "10.0.2." || udhcpc -i eth0
   wget -O mock_sensor.ko http://10.0.2.2:8000/mock_sensor.ko
   wget -O hazard_trigger http://10.0.2.2:8000/build-arm64/hazard_trigger
   chmod +x hazard_trigger

   # 3. Load upgraded driver
   insmod mock_sensor.ko
   dmesg | tail -n 10

   # 4. Baseline (no hazard):
   chrt -f 80 ./sensor_cli

   # 5. Run low-priority hazard_trigger in background (holds spin_lock_irqsave for 8 ms every ~58 ms!):
   ./hazard_trigger --spinlock &
   chrt -f 80 ./sensor_cli
   wait

   # 6. Now compare against the refactored sleepable-mutex ioctl (same 8 ms work, NO spinlock held!):
   ./hazard_trigger --safe &
   chrt -f 80 ./sensor_cli
   wait

   # 7. Unload cleanly
   rmmod mock_sensor && dmesg | tail -n 5
   ```
   **Observe:** Under `--spinlock`, even though `./sensor_cli` runs at **real-time `SCHED_FIFO` priority 80** and `hazard_trigger` runs at normal `SCHED_OTHER`, `max_us` jumps by **~8,000+ µs (8+ ms)**! Under `--safe`, the 8 ms spike **vanishes**!

*(Optional stretch for later: in Buildroot `make linux-menuconfig`, enable `General setup -> Configure standard kernel features (EXPERT)` and `PREEMPT_RT`, rebuild kernel, and test an **unrelated** RT task like `cyclictest` alongside `--spinlock`—under `PREEMPT_RT`, `cyclictest` stops suffering the 8 ms IRQ-off stall because `spinlock_t` stays preemptible, whereas `./sensor_cli` still waits if it contends on the same `mdev->lock` during `mdelay(8)`! Wait until after Unit 1.2.5 if you don't want a kernel rebuild now.)*

---

## 3. Structured Industry Codebase Reading Drill
Inspect your local Linux `6.12.27` doc: `~/automotive-labs/buildroot/output/build/linux-6.12.27/Documentation/locking/rt-mutex-design.rst` (or on Bootlin Elixir):
1. How does priority inheritance propagate through a *chain* of locks (Task A waits on Lock 1 owned by B, which waits on Lock 2 owned by C)?
2. What is **lock stealing** in Linux's `rt_mutex`, and why is it allowed while still bounding priority inversion?
3. Why can't `PREEMPT_RT` convert `raw_spinlock_t` into a sleeping `rt_mutex`?

## Answers (Code Read + Check):
1. 
2. 
3. 
