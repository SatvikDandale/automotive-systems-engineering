# Unit 1.3.3 — QNX Resource Managers, Fault Containment & Momentics SMP Tracing

> **Track:** Track 1 · **Module:** 1.3 (QNX Neutrino 8.0 Microkernel RTOS & SMP Mechanics)
> **Status:** Pre-generated README *(exact resource-manager C scaffold & `tracelogger` flags will be paired when we reach this unit)*
> **Goal:** Build a userspace QNX **Resource Manager** exposing `/dev/mock_sensor`, crash it deliberately to *feel* microkernel fault containment (contrasting directly with Unit 1.2.4's Linux kernel Oops!), and diagnose SMP thread timelines in **Momentics System Profiler** on Windows 11.

---

## 1. Mental Model & Theory

1. **QNX Resource Managers (Userspace Drivers):**
   - In Linux (Module 1.2), `/dev/mock_sensor` required an EL1 kernel module (`platform_driver` + `file_operations`).
   - In QNX, `/dev/mock_sensor` is a **normal userspace process**! It calls `resmgr_attach()` to register the pathname `/dev/mock_sensor` with the pathname manager, binds `iofunc_*` callbacks (`io_read`, `io_devctl`), and enters a `dispatch_block()` / `dispatch_handler()` IPC loop.
   - Any POSIX client calling `open("/dev/mock_sensor")` and `read()` transparently sends synchronous QNX IPC messages to your userspace server.
2. **SMP Tracing (`procnto-smp-instr` + `tracelogger` → Momentics):**
   - QNX's instrumented microkernel (`procnto-smp-instr`) records nanosecond-timestamped kernel events (thread ready/running, IPC `MsgSend`/`MsgReply`, IRQs, CPU migrations) into a `.kev` trace file via `tracelogger`.
   - Transfer the `.kev` file to Windows 11 and open it in **Momentics System Profiler** to visualize per-CPU Gantt timelines, preemption chains, and IPC stalls.

---

## 2. Lab Plan

### Step A — Minimal QNX Resource Manager (`/dev/mock_sensor`, Mode 1 & Mode 2 `TODO`)
Hand-type a compact ~80-line QNX resource manager (`qnx_mock_sensor.c`):
- Uses `dispatch_create()`, `iofunc_func_init()`, overrides `io_funcs.read` to return a monotonic timestamp + sequence counter, attaches `/dev/mock_sensor` via `resmgr_attach()`, and runs the dispatch loop.
- Compile with `qcc`, run it in the background on QNX QEMU, and test with `cat /dev/mock_sensor` or your C++17 client!

### Step B — Microkernel Fault Containment Proof (Compare Directly With Unit 1.2.4!)
1. Trigger a deliberate `SIGSEGV` (null dereference or `kill -SEGV`) inside `qnx_mock_sensor`.
2. **Observe:** The driver process dies cleanly, `/dev/mock_sensor` disappears, and **QNX keeps running with zero OS panic**! Respawn `qnx_mock_sensor` and watch clients resume immediately.

### Step C — Capture `.kev` SMP Trace & Automate `pytest` Verification
1. On the QNX target (booted with `procnto-smp-instr`), capture a 2-second trace while running your Unit 1.3.2 SMP producer-consumer + resource manager:
   ```sh
   tracelogger -s 2 -f /tmp/qnx_smp.kev
   ```
2. Copy `/tmp/qnx_smp.kev` to Windows 11 and open it in **Momentics System Profiler**—inspect per-CPU thread bands, confirm CPU pinning held, and trace one `MsgSend → MsgReply` IPC handoff.
3. Run a small `pytest` harness over SSH recording `clock_getres`, CPU affinity verification, and p50/p99/max latency—explicitly documenting **QEMU-KVM host scheduling caveats** (not bare-metal numbers!).

---

## 3. Structured Industry Codebase Reading Drill
Read QNX's official resource manager example (`resmgr_attach`, `dispatch_block`, `iofunc_read_default`) and QNX's SMP packet-forwarding architecture guide:
1. Map each QNX call (`resmgr_attach`, `io_funcs.read`, `MsgReply`) to its exact counterpart in your Module 1.2 Linux char driver (`misc_register`, `file_operations.read`, `copy_to_user`).
2. Why does QNX keep a thread pool (`thread_pool_start`) inside busy resource managers?
3. In an SMP Momentics trace, how do you visually spot a **ready-but-starved** thread vs. a thread **blocked on IPC (`REPLY`)**?

---

## 4. Module 1.3 Gate Preview (Challenge Before Module 1.4)
1. Walk through the exact cost and blast radius of `read("/dev/mock_sensor")` in Linux vs. QNX.
2. Read an SMP trace and pinpoint a priority inversion, IPC stall, or core-migration bottleneck.

## Answers (Code Read + Check):
1. 
2. 
3. 
