# Unit 1.2.4 — Kernel Observability & Crash Forensics (`ftrace`, `perf`, Oops Decoding)

> **Track:** Track 1 · **Module:** 1.2 (Linux Kernel Internals, Drivers & `PREEMPT_RT`)
> **Goal:** Pinpoint real kernel scheduling/IRQ/locking bottlenecks inside QEMU ARM64 using **`trace-cmd` (`ftrace`)** and **`perf` (TCG-safe software/tracepoint events)**, decode a deliberate kernel oops back to its exact C source line with `gdb-multiarch`/`addr2line`, and bridge software tracing to hardware JTAG & NVIDIA Nsight Systems.
> **Files in this directory:**
> - [README.md](./README.md) — Theory, Data Structures First, DRIVE OS mapping, step-by-step labs & check questions
> - [oops_demo/Makefile](./oops_demo/Makefile) — ARM64 Kbuild Makefile for the throwaway crash-forensics module
> - [oops_demo/oops_demo.c](./oops_demo/oops_demo.c) — Mode 1: Guided hand-type deliberate NULL-deref module (`trigger=1`)

---

## 1. Mental Model & Theory

### 1.1 Why Cloud APM / `printf` Fails in Real-Time Systems
Adding `printk()` or `std::cout` changes timing (**Heisenbug**—serial UART output itself takes milliseconds!) and only tells you *that* a deadline was missed—never *which* kernel thread, IRQ, or spinlock stole the CPU during those 8 milliseconds.

### 1.2 Data Structures First (Per-CPU Lock-Free `ftrace` Ring Buffer)
Why can `ftrace` record tens of thousands of kernel events per second with microsecond timestamps and almost zero interference?
- **Per-CPU Page-Linked Ring Buffers:** Instead of one global log file behind a single mutex (which would serialize every core!), Linux allocates a **separate lock-free ring buffer per CPU** (`/sys/kernel/tracing/per_cpu/cpu0/`, `cpu1/`, ...).
- Each buffer is a circular linked list of 4 KB pages. Recording a `sched_switch` event simply reserves a few bytes on the local CPU's current page (no cross-CPU cache bouncing!) and writes a compact binary record (`timestamp + event_id + prev_pid + next_pid`).
- Only when you run `trace-cmd report` *after* recording does userspace merge the per-CPU rings by timestamp and pretty-print them.

### 1.3 `ftrace` via `trace-cmd` (Targeted Events > Firehose!)
- Key events for RT debugging:
  - `sched:sched_wakeup` — exact timestamp a thread became runnable (`TASK_RUNNING`).
  - `sched:sched_switch` — exact timestamp the scheduler actually put that thread onto a CPU!
  - `irq:irq_handler_entry` / `irq:irq_handler_exit` — hardware IRQ arrival & duration.
  - **Wakeup Latency** = `t(sched_switch into task) - t(sched_wakeup of task)`.
- **QEMU TCG Rule:** Never enable unfiltered `function_graph` on all kernel functions under QEMU TCG (it traces every C function call and slows emulation by 10–50×). Stick to targeted tracepoints (`-e sched:sched_wakeup -e sched:sched_switch -e irq:irq_handler_entry`) or narrow function filters (`-g mock_ioctl`).

### 1.4 `perf` Under QEMU ARM64 TCG (Critical Caveat!)
QEMU ARM64 TCG emulates instructions in software and has **no real hardware PMU overflow interrupts**. Plain `perf record` (which defaults to hardware `cycles`) captures **0 samples** or fails!
Always specify **software or tracepoint events** under TCG:
- `perf stat -e context-switches,cpu-migrations,page-faults <cmd>`
- `perf record -e task-clock -g <cmd>` (or `-e cpu-clock`) → `perf report --stdio`

### 1.5 Kernel Oops Forensics (`gdb-multiarch` / `addr2line`)
When an EL1 driver dereferences `NULL`, Linux logs an **Oops** showing:
```text
Unable to handle kernel NULL pointer dereference at virtual address 0000000000000000
...
pc : trigger_null_deref+0x14/0x28 [oops_demo]
lr : oops_init+0x30/0x50 [oops_demo]
```
Because our Buildroot kernel has **`CONFIG_DEBUG_INFO_DWARF_TOOLCHAIN_DEFAULT=y`**, `oops_demo.ko` contains full DWARF line numbers! On your WSL2 host:
- **`gdb-multiarch -batch oops_demo.ko -ex "list *(trigger_null_deref+0x14)"`** jumps straight to the exact C file and line number!
- Or with `addr2line`: grab `trigger_null_deref`'s `.text` offset via Buildroot's `aarch64-buildroot-linux-gnu-nm oops_demo.ko`, add `0x14`, and pass **`-j .text`** (crucial on relocatable `.ko` files where `.text` and `.init.text` both start at VMA `0x0`!) to `aarch64-buildroot-linux-gnu-addr2line -e oops_demo.ko -j .text -f <sum>`. *(Or simply run Linux's built-in helper `$KDIR/scripts/faddr2line oops_demo.ko trigger_null_deref+0x14`!)*

### 1.6 Hardware JTAG / TRACE32 & NVIDIA DRIVE OS Mapping
- **When `ftrace`/`dmesg` goes dark:** If a driver triggers a hard deadlock with interrupts disabled (`local_irq_disable()` + infinite loop), even serial console and `ftrace` stop responding. On a real ECU bench, a **JTAG probe (Lauterbach TRACE32 / ARM DS)** halts the frozen core over dedicated debug pins and dumps the exact same `PC`/`LR` registers and RAM trace buffers post-mortem.
- **NVIDIA DRIVE OS Mapping:** On DRIVE Orin/Thor, **NVIDIA Nsight Systems** is the production observability tool—under the hood on the Linux VM, it literally captures Linux **`ftrace` (`sched_switch`, `irq`) + `perf`** and overlays them on the exact same unified microsecond timeline as CUDA kernels, DLA inference tasks, and `NvSciSync` fence waits!

---

## 2. Lab Plan (QEMU ARM64 Guest + WSL2 Host)

### Step A — Capture & Diagnose Your 8 ms Spinlock Hazard with `trace-cmd`
Inside QEMU ARM64 (with your Unit 1.2.3 `mock_sensor.ko` loaded, `sensor_cli`, and `hazard_trigger` available):
```sh
# 1. Ensure tracefs is mounted (Buildroot minimal rootfs may not mount it at boot):
mount | grep -q tracefs || mount -t tracefs nodev /sys/kernel/tracing

# 2. Record hrtimer + sched + irq trace while running the Unit 1.2.3 spinlock hazard:
./hazard_trigger --spinlock &
trace-cmd record -e hrtimer:hrtimer_expire_entry -e sched:sched_wakeup \
  -e sched:sched_switch -e irq:irq_handler_entry -- chrt -f 80 ./sensor_cli
wait

# 3. Inspect consecutive sensor_cli wakeups & hazard_trigger CPU holds:
trace-cmd report | grep -E "sensor_cli|hazard_trigger" | tail -n 80
```
**What to find in the trace (think carefully about the mechanics!):**
1. Because `hazard_trigger` holds `mdev->lock` (the **same lock** `mock_timer_cb` acquires *before* calling `wake_up_interruptible`), `sensor_cli`'s `sched_wakeup` is delayed until `hazard_trigger` releases the spinlock! Look for consecutive `sched_wakeup` timestamps targeting `sensor_cli`: normally they arrive every **~20 ms**, but when `hazard_trigger` wins the lock you will see a **~28 ms gap** while `hazard_trigger` runs uninterrupted on CPU inside `mock_ioctl()`!
2. **Bonus (direct `sched_wakeup → sched_switch` starvation):** Want to see a pure 8 ms `t_switch - t_wakeup` scheduler delay on an *unrelated* RT task? Pin both `cyclictest` and `hazard_trigger` to CPU 1:
   ```sh
   taskset -c 1 ./hazard_trigger --spinlock &
   trace-cmd record -e sched:sched_wakeup -e sched:sched_switch \
     -- cyclictest -m -p 80 -a 1 -t 1 -i 20000 -l 50 -q
   wait
   trace-cmd report | grep -E "cyclictest|hazard_trigger" | tail -n 60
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
