# Unit 1.2.5 — Rigorous RT Benchmarking (`cyclictest` + Custom `SCHED_FIFO` Harness Under Stress)

> **Track:** Track 1 · **Module:** 1.2 (Linux Kernel Internals, Drivers & `PREEMPT_RT`)
> **Status:** Pre-generated README *(exact `pytest` runner & flawed-benchmark audit exercise will be authored when we reach this unit)*
> **Goal:** Validate your measurement methodology against industry ground-truth **`cyclictest` (`rt-tests`)**, run an honest C++17 `SCHED_FIFO` + `mlockall` latency harness against `/dev/mock_sensor` under `stress-ng`, and write a crisp `ftrace` root-cause report on the worst outlier.

---

## 1. Mental Model & Theory

**The Golden Rule of Systems Benchmarking (from the Study Guide's 2026 QNX AI-benchmark cautionary tale):**
Never trust a latency chart until you verify the harness actually measures what it claims! Common bugs that invalidate RT benchmarks:
1. Using `CLOCK_REALTIME` instead of **`CLOCK_MONOTONIC`** (NTP/wall-clock jumps corrupt diffs).
2. Calling `std::cout`/`printf`, `std::vector::push_back` (malloc), or file I/O **inside** the timed loop (measuring stdio/malloc instead of wakeup latency!).
3. Forgetting **`mlockall(MCL_CURRENT | MCL_FUTURE)`** and stack pre-faulting (measuring page faults).
4. Forgetting **`sched_setaffinity()`** (measuring cross-core migration overhead).
5. Ignoring **`clock_getres()`** or host virtualization/TCG noise floor.

**Why `cyclictest` First:** `cyclictest` (from `rt-tests`) is the Linux RT community's standard ground-truth timer-wakeup benchmark. Running it first tells you the **noise floor** of QEMU ARM64 TCG before you ever blame your own driver!

---

## 2. Lab Plan (Inside QEMU ARM64 Guest)

### Step A — Establish Ground-Truth TCG Noise Floor (`cyclictest`)
Inside QEMU ARM64 (`-smp 2`):
```sh
# 1. Idle baseline (20 ms interval = 20000 us, SCHED_FIFO prio 80, pinned to CPU 1)
cyclictest -m -p 80 -a 1 -t 1 -i 20000 -l 200 -q

# 2. Stressed with stress-ng noisy neighbor (CPU + VM + I/O)
stress-ng --cpu 2 --vm 1 --vm-bytes 64M --timeout 15s &
cyclictest -m -p 80 -a 1 -t 1 -i 20000 -l 200 -q
```
Record `Min`, `Act`, `Avg`, and `Max` (µs) for both idle and stressed runs.

### Step B — Custom C++17 `SCHED_FIFO` + `mlockall` Harness (Mode 2 `TODO` + Mode 3)
Hand-type a clean, audited `rt_harness.cpp` reading 200 samples from `/dev/mock_sensor`:
- Verifies `clock_getres(CLOCK_MONOTONIC, ...)`.
- Pins to CPU 1 (`sched_setaffinity`), sets `SCHED_FIFO` priority 80 (`sched_setscheduler`), locks RAM (`mlockall`), and pre-allocates a fixed `std::array<int64_t, 200>` for timestamps (**zero** `cout` or `new` inside the measurement loop!).
- Prints CSV samples **only after** the loop finishes.

### Step C — Automated `pytest` Percentile Report + `ftrace` Outlier Root-Cause
Write a small Python/`pytest` script that parses the idle vs. `stress-ng` vs. `stress-ng + spinlock hazard` runs, computes **min, p50, p99, p99.9, max**, and write a **10-line root-cause summary** backed by a `trace-cmd` capture identifying the exact thread/IRQ behind your worst outlier.

---

## 3. Module 1.2 Gate Preview (Challenge Before Module 1.3)
Before moving to QNX (Module 1.3), we will run **Gate 1.2**:
1. Diagnose a mystery jitter spike in a live trace (`ftrace`).
2. Explain hard-IRQ sleeping rules and what `PREEMPT_RT` changes vs. keeps non-preemptible (`raw_spinlock_t`).
3. **Benchmark Audit:** I will hand you a deliberately flawed C++ latency benchmark—you must spot at least 3 measurement bugs.

## Answers / Observations:
- Idle `cyclictest` min/max:
- Stressed `cyclictest` min/max:
- Worst outlier root cause (from `ftrace`):
