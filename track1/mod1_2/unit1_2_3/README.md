# Unit 1.2.3 — Kernel Locking, `PREEMPT_RT` & Module 6 RTA Blocking-Time Bridge

> **Track:** Track 1 · **Module:** 1.2 (Linux Kernel Internals, Drivers & `PREEMPT_RT`)
> **Status:** Pre-generated README *(exact RTA script + driver locking hazard diff will be paired when we reach this unit)*
> **Goal:** Master Linux kernel synchronization primitives, understand what **`PREEMPT_RT`** actually changes under the hood, close your **Module 6 RTA fixed-point lab gap**, and *feel* a real kernel spinlock latency hazard in `/dev/mock_sensor`.

---

## 1. Mental Model & Theory

1. **Linux Kernel Locks (Know Every One!):**
   - `spinlock_t`: Busy-waits. On **vanilla Linux**, disables preemption (and interrupts if `_irqsave`)—fast, but a low-priority thread holding a spinlock blocks a `SCHED_FIFO` RT task on the same CPU!
   - `mutex`: Sleeps if contended (process context only).
   - `rt_mutex`: Sleeping lock with **Priority Inheritance (PI)** (directly solves the Mars Pathfinder priority inversion from Module 2!).
   - `raw_spinlock_t`: True non-preemptible spinlock even under `PREEMPT_RT` (reserved only for ultra-short scheduler/IRQ-controller critical sections).
   - **RCU (Read-Copy-Update):** Lock-free, wait-free readers with deferred reclamation—used heavily for read-mostly routing/config tables.
2. **What Mainlined `PREEMPT_RT` Actually Changes:**
   - Converts standard `spinlock_t` and `rwlock_t` into **sleeping, priority-inheriting `rt_mutex`es**!
   - Forces almost all hardware interrupts into **schedulable kernel threads (`irq/...`)**, so an unimportant USB/network IRQ can't preempt your priority-90 braking thread.
   - Leaves `raw_spinlock_t` and timer/scheduler internals truly atomic.
3. **Module 6 Bridge — Response Time Analysis (RTA) with Blocking $B_i$:**
   - Remember from Module 6: even if total CPU utilization $U < 69.3\%$, a real OS has non-preemptible blocking $B_i$ (e.g., a spinlock held for 8 ms). Fixed-point RTA computes worst-case response time iteratively:
     $$R_i^{(k+1)} = C_i + B_i + \sum_{j \in hp(i)} \left\lceil \frac{R_i^{(k)}}{T_j} \right\rceil C_j$$
   - If $R_i$ converges with $R_i \le D_i$, task $i$ is guaranteed schedulable; if $R_i > D_i$, it **misses its deadline**.

---

## 2. Lab Plan

### Lab A — Module 6 RTA Blocking-Time Solver (Mode 2 `TODO` — 30–45 Min, WSL2 Host)
Hand-type a compact ~50-line C++17 (or Python) fixed-point RTA calculator (`rta_check.cpp`):
1. Feed in a 3-task harmonic/non-harmonic set with $U \approx 55\%$ that passes cleanly when blocking $B_1 = 0$.
2. Inject a kernel spinlock blocking term $B_1 = 8\text{ ms}$ (simulating a bad driver holding a spinlock) and watch the highest-priority task's computed $R_1$ jump past its deadline $D_1$!

### Lab B — Feel a Real Kernel Locking Latency Hazard Inside QEMU ARM64
1. Add an `ioctl` command (`MOCK_IOCTL_INJECT_SPINLOCK_HAZARD`) to `/dev/mock_sensor` that acquires `spin_lock_irqsave()` and executes `mdelay(8)` (**8 ms**—large enough to stand out cleanly above QEMU TCG jitter; use `mdelay()`, not `udelay(8000)`, because ARM64's `MAX_UDELAY_MS` is 5 ms!).
2. Run a low-priority background helper calling that `ioctl` while your `SCHED_FIFO` userspace client reads 20 ms timer events from `/dev/mock_sensor`.
3. **Observe:** Your `SCHED_FIFO` reader suffers a sharp **~8+ ms wakeup spike** even though the culprit is a low-priority thread!
4. Refactor the driver critical section (move heavy work out of the spinlock / switch to a `mutex` where sleepable) and confirm the spike disappears.
5. *(Optional stretch if our Buildroot kernel version supports mainlined `CONFIG_PREEMPT_RT`: toggle `PREEMPT_RT` and observe `spinlock_t` preemption behavior directly.)*

---

## 3. Structured Industry Codebase Reading Drill (Bootlin Elixir)
Read Linux's official **`Documentation/locking/rt-mutex-design.rst`** (far clearer and more instructive than jumping cold into raw `kernel/locking/rtmutex.c`):
1. How does priority inheritance propagate through a *chain* of locks (Task A waits on B, which waits on C)?
2. What is **lock stealing** in Linux's `rt_mutex`, and why is it allowed for performance while still bounding priority inversion?
3. Why can't `PREEMPT_RT` convert `raw_spinlock_t` into a sleeping `rt_mutex`?

## Answers (Code Read + Check):
1. 
2. 
3. 
