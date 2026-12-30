# Unit 1.2.5 — Rigorous RT Benchmarking (`cyclictest` + Custom `SCHED_FIFO` Harness Under Stress)

> **Track:** Track 1 · **Module:** 1.2 (Linux Kernel Internals, Drivers & `PREEMPT_RT`)
> **Goal:** Establish your QEMU ARM64 TCG noise floor with industry ground-truth **`cyclictest` (`rt-tests`)**, build an honest C++17 `SCHED_FIFO` + `mlockall` latency harness against `/dev/mock_sensor` under `stress-ng` and your injected spinlock hazard, compute percentiles with `pytest`, and write a 10-line `ftrace` root-cause report on your worst outlier.
> **Files in this directory:**
> - [README.md](./README.md) — Theory, Data Structures First, DRIVE OS mapping, lab steps & Gate 1.2 preview
> - [CMakeLists.txt](./CMakeLists.txt) — Buildroot ARM64 CMake build for `rt_harness`
> - [rt_harness.cpp](./rt_harness.cpp) — Mode 2 (`TODO`): Audited C++17 `SCHED_FIFO` + `mlockall` benchmark harness
> - [test_latency_report.py](./test_latency_report.py) — Host WSL2 `pytest` percentile analyzer & regression check
> - [flawed_bench_audit.cpp](./flawed_bench_audit.cpp) — Gate 1.2 Challenge: Spot at least 3 measurement bugs!

---

## 1. Mental Model & Theory

### 1.1 The Golden Rule of Systems Benchmarking
*(Recall the 2026 QNX AI-benchmark cautionary tale from the Study Guide: never trust a latency chart until you verify the harness actually measures what it claims!)*

The **5 classic bugs** that silently invalidate real-time benchmarks:
1. **Wrong clock (`CLOCK_REALTIME`):** Wall-clock jumps (NTP/step adjustments) produce negative or absurd latency spikes. Always use **`CLOCK_MONOTONIC`** (and verify `clock_getres()`).
2. **I/O or allocation inside the hot loop:** Calling `std::cout`, `printf`, `std::vector::push_back()` (hidden `malloc`), or file writes *inside* the timed loop measures stdio/allocator jitter instead of kernel wakeup latency!
3. **Unpinned virtual memory:** Forgetting **`mlockall(MCL_CURRENT | MCL_FUTURE)`** and stack pre-faulting lets minor page faults add 10–100+ µs spikes mid-run (remember Unit 1.0.3!).
4. **Unpinned CPU affinity:** Forgetting **`sched_setaffinity()`** lets the scheduler migrate your thread across cores, paying cache cold-start and IPI latency.
5. **No baseline noise floor:** Measuring a driver inside QEMU ARM64 TCG without first running **`cyclictest`** can fool you into blaming your driver for host/emulator scheduling jitter.

### 1.2 Why `cyclictest` First?
`cyclictest` (from Linux `rt-tests`) is the industry-standard timer-wakeup latency benchmark. Running `cyclictest` idle vs. under `stress-ng` gives you the **honest QEMU ARM64 TCG noise floor** so you can distinguish emulator jitter from real kernel locking hazards (like our 8 ms spinlock bug).

### 1.3 Data Structures First (Pre-Allocated Sample Ring / Array & Exact Percentiles)
- **Zero-Allocation Measurement Buffer (`std::array<SampleRow, kSamples>`):** Before the timed loop starts, we allocate a fixed contiguous array of 200 structs, `mlockall()` it into RAM, and **touch every page** (`memset`) so zero page faults can happen while measuring. Only *after* the 200th sample finishes do we serialize the array to CSV on `stdout`.
- **Why Percentiles (`p50`, `p95`, `p99`, `max`) Beat Averages:** In automotive real-time systems, an average latency of 200 µs means nothing if **one** sample out of 200 hits 9,500 µs and misses a 5 ms braking deadline. Always report tail percentiles (`p50`, `p95`, `p99`, `max`) using nearest-rank indexing on the sorted sample array *(note: a genuine `p99.9` requires `n >= 1000` samples—on `n = 200`, `ceil(0.999 * 200) = 200`, which is identical to `max`!)*.

### 1.4 NVIDIA DRIVE OS Mapping
On **NVIDIA DRIVE OS (Orin / Thor)**, deterministic Linux workloads follow this exact playbook at the system level:
- Kernel boot cmdline reserves dedicated cores (`isolcpus=`, `nohz_full=`, `rcu_nocbs=`) and steers peripheral IRQs away from critical cores (`irqaffinity=`).
- Critical user processes lock memory (`mlockall`), pin affinity (`pthread_setaffinity_np` / `sched_setaffinity`), run `SCHED_FIFO`, and validate end-to-end camera-to-control tail latency budgets (`p99.9` / `max`) under full GPU/DLA/memory-bus stress—never idle!

---

## 2. Lab Plan

### Step A — Establish Ground-Truth QEMU TCG Noise Floor (`cyclictest`)
Inside QEMU ARM64 (`-smp 2`, logged in as `root`):
```sh
# 1. Idle baseline: 20 ms interval (20000 us), SCHED_FIFO prio 80, pinned to CPU 1, mlockall (-m), 200 loops
cyclictest -m -p 80 -a 1 -t 1 -i 20000 -l 200 -q

# 2. Stressed with stress-ng noisy neighbor (2 CPU workers + 1 VM worker using 64M):
stress-ng --cpu 2 --vm 1 --vm-bytes 64M --timeout 15s &
cyclictest -m -p 80 -a 1 -t 1 -i 20000 -l 200 -q
wait
```
Record `Min`, `Act`, `Avg`, `Max` (µs) in the **Answers / Observations** section at the bottom!

### Step B — Build & Run Your Audited `rt_harness` (Mode 2: `TODO`)
In `~/automotive-labs/mod1_2/unit1_2_5/` on WSL2 host:
1. Hand-type [CMakeLists.txt](./CMakeLists.txt) and [rt_harness.cpp](./rt_harness.cpp), filling in the **3 `TODO` blanks** (`CMakeLists.txt` automatically includes `../unit1_2_3/mock_sensor_uapi.h`—no copying needed!):
   - `TODO 1`: Pin the process to **CPU 1** via `sched_setaffinity()`.
   - `TODO 2`: Set **`SCHED_FIFO` priority 80** via `sched_setscheduler()`.
   - `TODO 3`: Lock all current & future RAM pages via **`mlockall(MCL_CURRENT | MCL_FUTURE)`**.
2. Cross-compile with Buildroot's `toolchainfile.cmake`:
   ```bash
   cmake -B build-arm64 -G Ninja \
     -DCMAKE_TOOLCHAIN_FILE="$HOME/automotive-labs/buildroot/output/host/share/buildroot/toolchainfile.cmake"
   cmake --build build-arm64
   ```
3. Pull `rt_harness` into QEMU (with Unit 1.2.3's `mock_sensor.ko` loaded and `hazard_trigger` present) and collect **3 CSV datasets** (`200 × 20 ms = 4.0 s` per run—note `--count 90` on `hazard_trigger` so it runs for ~5.2 s and covers the entire 4.0 s capture!):
   ```sh
   # Run 1: Idle baseline
   ./rt_harness > idle.csv

   # Run 2: Stressed with stress-ng (no driver bug)
   stress-ng --cpu 2 --vm 1 --vm-bytes 64M --timeout 10s &
   ./rt_harness > stressed.csv
   wait

   # Run 3: Stressed + 8 ms kernel spinlock hazard (covering full 4 s run!)
   stress-ng --cpu 2 --vm 1 --vm-bytes 64M --timeout 10s &
   ./hazard_trigger --spinlock --count 90 &
   ./rt_harness > hazard.csv
   wait
   ```

### Step C — Upload CSVs to WSL2, Run `pytest` & Write `ftrace` Root-Cause
1. **Upload the 3 CSVs from QEMU back to WSL2 (`~/automotive-labs/mod1_2/unit1_2_5/data/`):**
   In a WSL2 terminal, start a tiny 1-command HTTP POST receiver:
   ```bash
   mkdir -p ~/automotive-labs/mod1_2/unit1_2_5/data
   cd ~/automotive-labs/mod1_2/unit1_2_5/data
   python3 -c '
   import http.server, os
   class H(http.server.BaseHTTPRequestHandler):
       def do_POST(self):
           n = int(self.headers.get("Content-Length", 0))
           name = os.path.basename(self.path)
           open(name, "wb").write(self.rfile.read(n))
           self.send_response(200); self.end_headers()
           print(f"saved {name} ({n} bytes)")
   http.server.HTTPServer(("", 8001), H).serve_forever()
   '
   ```
   Inside QEMU, push all 3 files in 1 second via BusyBox `wget --post-file`:
   ```sh
   for f in idle.csv stressed.csv hazard.csv; do
     wget --post-file="$f" -O /dev/null "http://10.0.2.2:8001/$f"
   done
   ```
   *(Press `Ctrl+C` on the WSL2 receiver once all 3 files say `saved`.)*
2. Hand-type [test_latency_report.py](./test_latency_report.py) into `~/automotive-labs/mod1_2/unit1_2_5/` on WSL2 host and run:
   ```bash
   pytest -s test_latency_report.py
   ```
3. Capture one `trace-cmd` run during the `hazard` scenario (as in Unit 1.2.4) and write a crisp **5–10 line root-cause summary** below naming the exact thread/syscall/function responsible for your worst outlier.

---

## 3. Module 1.2 Gate Preview (Challenge Before Module 1.3 — QNX!)
Before we move to Module 1.3 (QNX Neutrino 8.0), we will run **Gate 1.2**:
1. **Trace Forensics:** Explain your worst latency outlier from `ftrace` (`sched_wakeup` → `sched_switch` + culprit thread/lock).
2. **Kernel RT Rules:** Why do `kmalloc(..., GFP_KERNEL)` and `mutex_lock()` fail in hard-IRQ context, and what does `PREEMPT_RT` convert vs. keep non-preemptible (`raw_spinlock_t`)?
3. **Flawed Benchmark Audit:** Read [flawed_bench_audit.cpp](./flawed_bench_audit.cpp) and identify **at least 3 measurement bugs** that invalidate its numbers!

## Answers / Observations:
- Idle `cyclictest` min/avg/max (µs): T: 0 (  131) P:80 I:20000 C:    200 Min:    158 Act:  355 Avg:  468 Max:    1302
- Stressed `cyclictest` min/avg/max (µs): T: 0 (  134) P:80 I:20000 C:    200 Min:    168 Act:  663 Avg:  433 Max:    3126
- `pytest` summary (`idle` vs. `stressed` vs. `hazard` p50/p99/max):
- Worst outlier root cause (5–10 lines backed by `ftrace`):
