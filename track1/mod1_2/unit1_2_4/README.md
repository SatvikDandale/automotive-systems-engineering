# Unit 1.2.4 — Kernel Observability & Crash Forensics (`ftrace`, `perf`, Oops Decoding)

> **Track:** Track 1 · **Module:** 1.2 (Linux Kernel Internals, Drivers & `PREEMPT_RT`)
> **Status:** Pre-generated README *(exact `trace-cmd` & oops-module commands verified against our Buildroot kernel when we reach this unit)*
> **Goal:** Pinpoint real kernel scheduling/IRQ/locking bottlenecks inside QEMU ARM64 using **`trace-cmd` (`ftrace`)** and **`perf` (software/tracepoint events)**, decode a deliberate kernel oops back to source line with `addr2line`/`gdb`, and map software tracing to hardware JTAG.

---

## 1. Mental Model & Theory

1. **Why Cloud APM / `printf` Fails in Real-Time Systems:** Logging changes timing (Heisenbug) and only tells you *that* a deadline was missed—not *which* kernel thread, IRQ, or spinlock stole the CPU during those 8 milliseconds.
2. **`ftrace` via `trace-cmd` (Microsecond Event Timeline):**
   - Built into Linux's kernel ring buffers (`/sys/kernel/tracing/`).
   - Key tracepoints: `sched:sched_switch` (exact context switches with PIDs/priorities), `irq:irq_handler_entry` / `exit`, plus `preemptoff` / `irqsoff` latency tracers.
   - **QEMU TCG Rule:** Avoid running full `function_graph` tracing on high-frequency paths inside TCG (it traces every single kernel function call and slows TCG dramatically); use targeted `sched_switch` + `irq` events or narrow `-g <func>` filters.
3. **`perf` Inside QEMU ARM64 TCG (Critical Caveat!):**
   - QEMU TCG has **no real hardware PMU overflow interrupts**, so plain `perf record` (which defaults to HW `cycles`) captures **0 samples** or errors!
   - Always use **software & tracepoint events** under TCG:
     - `perf stat -e context-switches,cpu-migrations,page-faults <cmd>`
     - `perf record -e task-clock -g <cmd>` / `perf record -e cpu-clock -g <cmd>` → `perf report`
4. **Kernel Oops Forensics (`addr2line` / `gdb-multiarch`):**
   - When a driver dereferences `NULL` in EL1, the kernel dumps a register + call-stack **Oops** showing `pc : bad_func+0x1c/0x40 [oops_demo]`. Combined with debug symbols (`-g` / `vmlinux` / unstripped `.ko`), `aarch64-linux-gnu-addr2line` resolves that hex offset directly to `file.c:line`!
5. **Hardware JTAG / TRACE32 Bridge (Conceptual — ₹0):**
   - What if a hard deadlock with interrupts disabled freezes the CPU so even serial `dmesg` / `ftrace` stops printing? On a real ECU bench, a hardware probe (Lauterbach TRACE32 / JTAG) halts the core over debug pins and dumps the exact same `PC`/`LR`/registers and RAM ring buffers post-mortem.

---

## 2. Lab Plan (Inside QEMU ARM64 Guest + WSL2 Host Decode)

### Step A — Capture & Read an `ftrace` Timeline (`trace-cmd`)
Inside QEMU ARM64, while running your Unit 1.2.3 `/dev/mock_sensor` reader + injected 8 ms spinlock hazard:
```sh
trace-cmd record -e sched:sched_wakeup -e sched:sched_switch -e irq:irq_handler_entry -- ./sensor_client
trace-cmd report | head -n 60
```
Find the exact timestamp gap where your `sensor_client` became runnable (`sched_wakeup`) vs. when it actually got scheduled (`sched_switch`), and identify the exact PID/kernel function holding the CPU during that window!

### Step B — Profile with `perf` (TCG-Safe Software Events)
```sh
perf stat -e context-switches,cpu-migrations,page-faults ./sensor_client
perf record -e task-clock -g ./sensor_client
perf report --stdio | head -n 40
```

### Step C — Deliberate Kernel Oops & Post-Mortem Decode (Mode 1)
1. Build a tiny 20-line throwaway module (`oops_demo.ko`) that intentionally dereferences a `NULL` pointer inside a helper function on `insmod` (or via `/proc` write).
2. Capture the `dmesg` Oops output (`pc : ...+0x...`).
3. Back on your WSL2 host, resolve the exact offending source line using `gdb-multiarch oops_demo.ko -ex "list *(bad_func+0x1c)"` (or add `bad_func`'s symbol address from `aarch64-linux-gnu-nm` to `0x1c` before passing the combined address to `aarch64-linux-gnu-addr2line -e oops_demo.ko -f`).

---

## 3. Check Questions
1. Why does plain `perf record` (default `cycles`) fail or show 0 samples under QEMU ARM64 TCG, and which events work reliably instead?
2. In an `ftrace` `sched_switch` timeline, how do you distinguish *wakeup latency* (runnable but waiting for CPU) from *execution time* (actually running on CPU)?
3. When would an automotive systems engineer need a hardware JTAG probe (TRACE32) instead of `ftrace`/`dmesg`?

## Answers:
1. 
2. 
3. 
