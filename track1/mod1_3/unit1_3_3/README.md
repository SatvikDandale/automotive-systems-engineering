# Unit 1.3.3 — QNX Resource Managers, Fault Containment & Momentics SMP Tracing

> **Track:** Track 1 · **Module:** 1.3 (QNX Neutrino 8.0 Microkernel RTOS & SMP Mechanics)
> **Status:** Active
> **Goal:** Build a userspace QNX **Resource Manager** exposing `/dev/mock_sensor`, crash it deliberately to *feel* microkernel fault containment (contrasting directly with Unit 1.2.4's Linux kernel Oops!), and capture/inspect an SMP `.kev` trace via `tracelogger` (in **Momentics System Profiler** on Windows 11 or CLI `traceprinter` in WSL2).

---

## 1. Mental Model & Theory *(Overview Only — No Commands to Run Here)*

1. **QNX Resource Managers (Userspace Drivers):**
   - In Linux (Module 1.2), `/dev/mock_sensor` required an EL1 kernel module (`platform_driver` + `file_operations`).
   - In QNX, `/dev/mock_sensor` is a **normal userspace process**! It calls `resmgr_attach()` to register `/dev/mock_sensor` with the pathname manager, binds `iofunc_*` callbacks (`io_funcs.read`), and runs a `dispatch_block()` / `dispatch_handler()` IPC loop.
   - Any POSIX client calling `open("/dev/mock_sensor")` and `read()` transparently sends synchronous QNX IPC messages to your userspace server, which replies directly with `MsgReply()`.
2. **SMP Tracing (`procnto-smp-instr` + `tracelogger` → `.kev`):**
   - Your QSTI image already runs `procnto-smp-instr`, which records nanosecond-timestamped kernel events (thread ready/running, IPC `MsgSend`/`MsgReply`, IRQs, CPU migrations) into a `.kev` trace file via `tracelogger`.
   - Open the `.kev` file in **Momentics System Profiler on Windows 11** (visual Gantt timeline) or inspect it from WSL2 with QNX's CLI `traceprinter`.

---

## 2. Lab Steps (Complete Copy-Paste Commands)

### Step A — Cross-Compile & Deploy `qnx_mock_sensor` (Run on WSL2)
Hand-type [qnx_mock_sensor.c](./qnx_mock_sensor.c) into `~/automotive-labs/mod1_3/unit1_3_3/qnx_mock_sensor.c`, then build and deploy:
```bash
mkdir -p ~/automotive-labs/mod1_3/unit1_3_3
cd ~/automotive-labs/mod1_3/unit1_3_3
source ~/qnx800/qnxsdp-env.sh
qcc -Vgcc_ntox86_64 -std=c11 -D_QNX_SOURCE -Wall -Wextra -Wconversion -Werror -O2 \
  qnx_mock_sensor.c -o qnx_mock_sensor
file qnx_mock_sensor
scp -P 2222 qnx_mock_sensor qnxuser@localhost:/tmp/qnx_mock_sensor
```
*(Password for `qnxuser` is `qnxuser`. If QNX QEMU is not running yet, boot it in another WSL2 terminal with:)*
```bash
qemu-system-x86_64 \
  -enable-kvm -cpu host -smp 4 -m 2G \
  -drive file="$HOME/qnx800/images/qemu/qemu/output/disk-qemu",if=ide,format=raw \
  -netdev user,id=net0,hostfwd=tcp::2222-:22 \
  -device virtio-net-pci,netdev=net0 \
  -nographic
```

### Step B — Start & Test `/dev/mock_sensor` (Run Inside QNX QEMU)
```sh
chmod +x /tmp/qnx_mock_sensor
/tmp/qnx_mock_sensor &
ls -l /dev/mock_sensor
cat /dev/mock_sensor
cat /dev/mock_sensor
cat /dev/mock_sensor
```
*(Observe `seq=0`, `seq=1`, `seq=2` with monotonically increasing `t_ns=...` values!)*

### Step C — Microkernel Fault Containment Proof (Run Inside QNX QEMU)
Kill the driver with `SIGSEGV` and compare directly against Unit 1.2.4's Linux kernel Oops:
```sh
pidin | grep qnx_mock_sensor
kill -SEGV $(pidin -P qnx_mock_sensor -F "%a" | tail -n 1)
sleep 1
ls -l /dev/mock_sensor
uname -a
```
*(Expected: `qnx_mock_sensor` dies cleanly, `/dev/mock_sensor` disappears, and **QNX stays completely alive with zero panic or reboot**!)*

Now respawn it and confirm clients work immediately:
```sh
/tmp/qnx_mock_sensor &
sleep 1
cat /dev/mock_sensor
```

### Step D — Capture an SMP `.kev` Trace (Run Inside QNX QEMU)
Capture a 3-second kernel trace while running your Unit 1.3.2 SMP workload (`qnx_smp_lab`) alongside reads from `/dev/mock_sensor`:
```sh
tracelogger -s 3 -f /dev/shmem/qnx_smp.kev &
TRACE_PID=$!
/tmp/qnx_smp_lab &
for i in 1 2 3 4 5; do cat /dev/mock_sensor; sleep 0.2; done
wait $TRACE_PID
ls -lh /dev/shmem/qnx_smp.kev
```
*(If `/tmp/qnx_smp_lab` isn't there, copy it from WSL2 first with `scp -P 2222 ~/automotive-labs/mod1_3/unit1_3_2/qnx_smp_lab qnxuser@localhost:/tmp/qnx_smp_lab` and run `chmod +x /tmp/qnx_smp_lab`.)*

### Step E — Pull `.kev` Out of QNX & Inspect (Run on WSL2 / Windows 11)
On **WSL2**:
```bash
scp -P 2222 qnxuser@localhost:/dev/shmem/qnx_smp.kev ~/automotive-labs/mod1_3/unit1_3_3/qnx_smp.kev
ls -lh ~/automotive-labs/mod1_3/unit1_3_3/qnx_smp.kev
```
Quick CLI preview on **WSL2** (optional, works even without Momentics GUI):
```bash
source ~/qnx800/qnxsdp-env.sh
traceprinter -f ~/automotive-labs/mod1_3/unit1_3_3/qnx_smp.kev | head -n 60
```
Visual inspection in **Momentics System Profiler (Windows 11)**:
1. Open **QNX Momentics IDE 8.0** → **File → Open File…**
2. Browse to `\\wsl$\Ubuntu\home\satvik\automotive-labs\mod1_3\unit1_3_3\qnx_smp.kev` (or copy it to Windows first).
3. Switch to **System Profiler** perspective and verify:
   - `qnx_smp_lab` Producer stayed pinned on **CPU 1** (prio 60) and Consumer on **CPU 2** (prio 62).
   - Locate one `cat` → `qnx_mock_sensor` synchronous `MsgSend → MsgReply` IPC exchange.

*(Note: Because QNX is running inside QEMU-KVM on a Windows 11 host, host OS scheduling introduces jitter — treat latency numbers as VM-relative behavior, not bare-metal QNX figures.)*

---

## 3. Structured Industry Codebase Reading Drill
Compare your `qnx_mock_sensor.c` directly against Module 1.2's Linux `mock_sensor.c` and QNX's resource manager model:
1. Map each QNX call (`resmgr_attach`, `io_funcs.read`, `MsgReply`) to its exact counterpart in your Module 1.2 Linux char driver (`misc_register`/`platform_driver`, `file_operations.read`, `copy_to_user`).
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
