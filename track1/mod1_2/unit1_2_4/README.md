# Unit 1.2.4 — Kernel Observability & Crash Forensics (`ftrace`, `perf`, Oops Decoding)

> **Track:** Track 1 · **Module:** 1.2 (Linux Kernel Internals, Drivers & `PREEMPT_RT`)
> **Goal:** Pinpoint real kernel scheduling/IRQ/locking bottlenecks inside QEMU ARM64 using **`trace-cmd` (`ftrace`)** and **`perf` (TCG-safe software/tracepoint events)**, decode a deliberate kernel oops back to its exact C source line with `gdb-multiarch`/`addr2line`, and bridge software tracing to hardware JTAG & NVIDIA Nsight Systems.
> **Files in this directory:**
> - [README.md](./README.md) — Theory, Data Structures First, DRIVE OS mapping, step-by-step labs & check questions
> - [oops_demo/Makefile](./oops_demo/Makefile) — ARM64 Kbuild Makefile for the throwaway crash-forensics module
> - [oops_demo/oops_demo.c](./oops_demo/oops_demo.c) — Mode 1: Guided hand-type deliberate NULL-deref module (`trigger=1`)

---

## 1. Mental Model & Theory

> **Quick 10-Second Map:** In this unit you learn three tools — **`trace-cmd`** (timeline flight recorder), **`perf`** (CPU-time profiler), and **`gdb-multiarch`** (crash-line decoder for a broken module you trigger in Step C). Read the short summaries below, then jump straight into **Step A** — the real output makes them click immediately.

### 1.1 Why `printf` / Cloud Logs Fail in Real-Time Systems
Adding `printk()` or `std::cout` changes timing (**Heisenbug** — printing to the serial console itself takes milliseconds) and only tells you *that* a deadline was missed, never *which* thread or spinlock stole the CPU.

### 1.2 Data Structures First (Per-CPU Lock-Free `ftrace` Ring Buffer)
Why can `ftrace` record thousands of events per second without slowing down the system?
- Instead of one shared log file behind a single lock (which would stall every core), Linux gives **each CPU core its own circular linked list of 4 KB pages** (`/sys/kernel/tracing/per_cpu/cpu0/`, `cpu1/`, ...).
- Logging an event just writes a few bytes (`timestamp + event + pid`) onto the local core's buffer — no waiting on other cores.
- Only *after* recording does `trace-cmd report` merge the per-CPU buffers in timestamp order and print them.

### 1.3 `ftrace` via `trace-cmd` (The Flight Data Recorder)
Three events explain almost every real-time latency spike:
- **`sched:sched_wakeup`** — *"thread just became ready to run."*
- **`sched:sched_switch`** — *"scheduler actually put the thread onto a CPU."*
- **`irq:irq_handler_entry` / `exit`** — *"hardware interrupt started / finished."*
- **Wakeup Latency** = `t(sched_switch into task) - t(sched_wakeup of task)`.

> **QEMU Tip:** Don't trace *every* kernel function (`function_graph` without a filter) under QEMU — it slows emulation 10–50×. Stick to the targeted events above.

### 1.4 `perf` Under QEMU ARM64 TCG (The CPU Profiler)
`perf` shows *which functions* burned CPU time. Plain `perf record` tries to use hardware CPU performance counters, which QEMU TCG doesn't emulate (so it captures **0 samples**). Always pass a **software event** under QEMU:
- `perf stat -e context-switches,cpu-migrations,page-faults <cmd>`
- `perf record -e task-clock -g <cmd>` → `perf report --stdio`

### 1.5 Kernel Oops Forensics *(Preview of Step C — You Will Run This!)*
When a kernel driver crashes (e.g., dereferences `NULL`), Linux prints an **Oops** containing the exact function and byte offset where it died:
```text
Unable to handle kernel NULL pointer dereference at virtual address 0000000000000000
...
pc : trigger_null_deref+0x14/0x28 [oops_demo]
lr : oops_init+0x30/0x50 [oops_demo]
```
Because our Buildroot kernel includes debug info (`CONFIG_DEBUG_INFO_DWARF_TOOLCHAIN_DEFAULT=y`), you don't need to guess — on your WSL2 host you run **one command**:
```bash
gdb-multiarch -batch oops_demo.ko -ex "list *(trigger_null_deref+0x14)"
```
and GDB prints the exact C file and line number. *(In Step C, we trigger this on a tiny throwaway module `oops_demo.ko` and decode it ourselves. `addr2line` and `scripts/faddr2line` are optional alternatives noted in Step C.)*

### 1.6 Hardware JTAG / TRACE32 & NVIDIA DRIVE OS Mapping
- **When `dmesg`/`ftrace` goes dead:** If a driver freezes the CPU with interrupts disabled (`local_irq_disable()` + infinite loop), software logging stops too. On a real board, engineers plug in a **JTAG debug probe** (e.g., Lauterbach TRACE32) to halt the frozen core over physical debug pins and read `PC`/`LR` directly.
- **NVIDIA DRIVE OS Mapping:** **NVIDIA Nsight Systems** collects Linux **`ftrace` + `perf`** on the Linux VM and overlays them on one timeline alongside GPU/DLA work and `NvSciSync` fence waits.

---

## 2. Lab Plan (QEMU ARM64 Guest + WSL2 Host)

### Step A — Capture & Diagnose Your 8 ms Spinlock Hazard with `trace-cmd`
Inside QEMU ARM64 (with your Unit 1.2.3 `mock_sensor.ko` loaded, `sensor_cli`, and `hazard_trigger` available):
```sh
# 1. Ensure Unit 1.2.3's driver is loaded and tracefs is mounted:
ls /dev/mock_sensor >/dev/null 2>&1 || insmod mock_sensor.ko
mount | grep -q tracefs || mount -t tracefs nodev /sys/kernel/tracing

# 2. Record timer + sched + irq trace while running the Unit 1.2.3 spinlock hazard
#    (--count 60 keeps hazard_trigger running ~3.5 s so it overlaps trace-cmd cleanly):
./hazard_trigger --spinlock --count 60 &
trace-cmd record -e timer:hrtimer_expire_entry -e sched:sched_wakeup \
  -e sched:sched_switch -e irq:irq_handler_entry -- chrt -f 80 ./sensor_cli
wait

# 3. Inspect consecutive sensor_cli wakeups & hazard_trigger CPU holds:
trace-cmd report | grep -E "sensor_cli|hazard_trigger" | head -n 60
```
**What to find in the trace (think carefully about the mechanics!):**
1. Because `hazard_trigger` holds `mdev->lock` (the **same lock** `mock_timer_cb` acquires *before* calling `wake_up_interruptible`), `sensor_cli`'s `sched_wakeup` is delayed until `hazard_trigger` releases the spinlock! Look for consecutive `sched_wakeup` timestamps targeting `sensor_cli`: normally they arrive every **~20 ms**, but when `hazard_trigger` wins the lock you will see a **~28 ms gap** while `hazard_trigger` runs uninterrupted on CPU inside `mock_ioctl()`!
2. **Bonus (direct `sched_wakeup → sched_switch` starvation with `cyclictest`):** Run `cyclictest` pinned to CPU 1 (`-a 1`) alongside `hazard_trigger --spinlock --count 60`:
   ```sh
   ./hazard_trigger --spinlock --count 60 &
   trace-cmd record -e sched:sched_wakeup -e sched:sched_switch \
     -- cyclictest -m -p 80 -a 1 -t 1 -i 20000 -l 50 -q
   wait
   trace-cmd report | grep -E "cyclictest|hazard_trigger" | head -n 60
   ```
   Here `cyclictest`'s `sched_wakeup` fires while `hazard_trigger` has local IRQs/preemption disabled on CPU 1—so `t(sched_switch into cyclictest) - t(sched_wakeup)` directly spans the **~8 ms** spinlock window!

### Step B — Profile Context Switches & Call Graphs with TCG-Safe `perf`
Inside QEMU ARM64:
```sh
# 1. Software counters on blocking reader (works reliably under QEMU TCG!):
perf stat -e context-switches,cpu-migrations,page-faults ./sensor_cli

# 2. Call-graph sampling using software task-clock:
# Profile hazard_trigger --spinlock (~240 ms real CPU burn in mock_ioctl -> mdelay;
# sensor_cli sleeps >99% of the time so task-clock would capture almost 0 samples!)
perf record -e task-clock -g ./hazard_trigger --spinlock
perf report --stdio | head -n 40
```

### Step C — Trigger a Deliberate Kernel Oops & Decode to Source Line (Mode 1)
1. On WSL2 host, in `~/automotive-labs/mod1_2/unit1_2_4/oops_demo/`:
   - Hand-type [oops_demo/Makefile](./oops_demo/Makefile) and [oops_demo/oops_demo.c](./oops_demo/oops_demo.c).
   - Build:
     ```bash
     export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
     make
     ```
2. Serve `oops_demo.ko` via `python3 -m http.server 8000` and `wget` it into QEMU.
3. Inside QEMU, test safe load first, then trigger the Oops:
   ```sh
   # Safe load (trigger defaults to 0):
   insmod oops_demo.ko && rmmod oops_demo

   # Deliberate NULL dereference in EL1:
   insmod oops_demo.ko trigger=1
   ```
4. **Observe the Oops on the serial console** (note: `insmod` gets killed with `Segmentation fault` / `Killed`, while the kernel logs the full ARM64 `pc : trigger_null_deref+0x.../0x... [oops_demo]` stack trace!). Copy down the exact `trigger_null_deref+0xXX` offset!
5. Back on your **WSL2 host** (inside `~/automotive-labs/mod1_2/unit1_2_4/oops_demo/`), resolve that offset straight to the offending C line:
   ```bash
   # Replace 0x14 with the exact hex offset printed in your Oops!
   gdb-multiarch -batch oops_demo.ko -ex "list *(trigger_null_deref+0x14)"
   ```
   *(You can also verify with `addr2line`: grab `trigger_null_deref`'s offset with `~/automotive-labs/buildroot/output/host/bin/aarch64-buildroot-linux-gnu-nm oops_demo.ko | grep trigger_null_deref`, add the hex offset, and run `~/automotive-labs/buildroot/output/host/bin/aarch64-buildroot-linux-gnu-addr2line -e oops_demo.ko -j .text -f <sum>` — or simply `~/automotive-labs/buildroot/output/build/linux-6.12.27/scripts/faddr2line oops_demo.ko trigger_null_deref+0x14`.)*
6. Exit QEMU (`Ctrl+A, X`) and restart it cleanly for Unit 1.2.5, since an Oops leaves the kernel tainted.

---

## 3. Check Questions
1. Why does plain `perf record` (default hardware `cycles`) fail or capture 0 samples under QEMU ARM64 TCG, and which events work reliably instead?
2. In an `ftrace` timeline, how do you calculate **wakeup latency** vs. **execution time** from `sched_wakeup` and `sched_switch` timestamps?
3. When would an automotive systems engineer need a hardware JTAG probe (TRACE32) instead of `ftrace`/`dmesg`?

## Answers:
1. 
2. 
3. 
