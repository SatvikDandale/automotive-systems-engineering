# Unit 1.2.2 — MMIO, Interrupts (Hard vs. Threaded IRQs), Wait Queues & DMA Coherency

> **Track:** Track 1 · **Module:** 1.2 (Linux Kernel Internals, Drivers & `PREEMPT_RT`)
> **Goal:** Upgrade `/dev/mock_sensor` to map your Unit 1.1.3 `reserved-memory` (`0x5f000000`, `no-map;`) with real `devm_ioremap()` + `readl()`/`writel()`, drive blocking userspace reads via a 20 ms `hrtimer` (atomic hard-IRQ context) + wait queue, master hard vs. threaded IRQ & DMA coherency rules, and connect to **NVIDIA DRIVE OS (`NvSciBuf`/`NvSciSync`)** + cockpit **DRM/vGPU**.
> **Files in this directory:**
> - [README.md](./README.md) — Theory, Data Structures First, DRIVE OS mapping, lab steps & Bootlin drill
> - [Makefile](./Makefile) — Out-of-tree ARM64 Kbuild Makefile
> - [mock_sensor_uapi.h](./mock_sensor_uapi.h) — Upgraded ABI header (`struct mock_sample` with `ktime_ns`)
> - [mock_sensor.c](./mock_sensor.c) — Mode 2 (`TODO`): MMIO + `hrtimer` + ring buffer + wait queue driver
> - [CMakeLists.txt](./CMakeLists.txt) — Buildroot ARM64 CMake build for your Mode 3 client

---

## 1. Mental Model & Theory

### 1.1 Real MMIO Access (`devm_ioremap`, `readl`, `writel`)
*(Closes our Unit 1.0.5 deferral with real Linux kernel MMIO!)*
- Once the ARM64 MMU is enabled, physical peripheral addresses (and `no-map;` `reserved-memory` regions) cannot be dereferenced directly.
- **`devm_ioremap(&pdev->dev, phys_addr, size)`** maps a physical address range into kernel virtual memory as **Device memory** (`void __iomem *`). Because our Unit 1.1.3 Device Tree node marked `mock_sensor_mem@5f000000` as **`no-map;`**, Linux excluded it from the normal cached RAM linear map—so mapping it as Device memory avoids ARMv8 mismatched-attribute UB.
- Always touch `void __iomem *` using **`readl(addr)` / `writel(val, addr)`**—never raw `*ptr`! On ARM64, `readl`/`writel` combine `volatile` loads/stores with hardware ordering barriers (`dmb`/`dsb`) so register writes reach the peripheral in exact program order.

### 1.2 Hard IRQ (Top Half) vs. Threaded IRQ (Bottom Half) — The Golden Rule
| Context | Can Sleep? | Preemptible? | Typical Work |
|---|---|---|---|
| **Hard IRQ (Top Half)** & `hrtimer` | **NEVER!** | No (local IRQs disabled; only NMI/pseudo-NMI) | Ack hardware register, read timestamp/FIFO, wake bottom half or wait queue |
| **Threaded IRQ (`request_threaded_irq`)** | **Yes** (`mutex`, `msleep`, `GFP_KERNEL`) | **Yes** (real schedulable `irq/<n>-...` kernel thread!) | I2C/SPI transfers, heavy parsing, memory allocation |
| **Process Context (`read`/`ioctl`)** | **Yes** | **Yes** | `wait_event_interruptible`, `copy_to_user` |

**Why sleeping in a Hard IRQ kills the kernel:** A hard IRQ hijacks whatever unrelated thread happened to be running on that CPU. There is no owning task for the scheduler to put to sleep—calling `mutex_lock()`, `msleep()`, `kmalloc(..., GFP_KERNEL)`, or `copy_to_user()` in hard-IRQ context triggers a fatal `BUG: scheduling while atomic` or instant deadlock!

### 1.3 DMA & Cache Coherency (Why Peripherals See Stale RAM!)
Peripherals with DMA engines read/write **physical RAM directly**, bypassing the CPU's L1/L2 caches (unless the SoC interconnect provides hardware cache coherency like ARM ACE/CHI with `dma-coherent` in DT):
1. **Coherent DMA (`dma_alloc_coherent`):** Allocates uncached (or hardware-coherent) memory. Zero manual cache flushes; great for small control/descriptor rings (Ethernet, VirtIO).
2. **Streaming DMA (`dma_map_single` / `dma_unmap_single` / `dma_sync_single_for_cpu`):** Keeps normal **fast cached RAM** for huge payloads (4K camera / radar frames), and explicitly cleans (`DMA_TO_DEVICE`) or invalidates (`DMA_FROM_DEVICE`) CPU cache lines at ownership handoff boundaries.

### 1.4 Cockpit Display / GPU Breadth (DRM/KMS & vGPU)
Automotive digital clusters and IVI displays run on Linux **DRM/KMS** (Direct Rendering Manager / Kernel Mode Setting) for atomic framebuffer flips, hardware composition planes, and VSync events. When a single automotive SoC runs both a safety instrument cluster VM and an Android/Linux IVI VM, the GPU is shared via **virtio-gpu** (para-virtualized) or hardware **SR-IOV vGPU** (dedicated hardware virtual functions).

### 1.5 Data Structures First (Kernel Ring Buffer + Wait Queue)
*(Pause and make sure both data structures are crystal clear before coding!)*
1. **Wait Queue (`wait_queue_head_t`):**
   - Think of a wait queue as a **blocking condition-variable queue inside the kernel**.
   - A userspace thread calling `read()` checks if data is ready (`count > 0`). If not, **`wait_event_interruptible(wq, condition)`** puts the process into `TASK_INTERRUPTIBLE` sleep, appends it to `wq`'s linked list, and yields the CPU (**0% busy-wait CPU burn!**).
   - Later, when the `hrtimer` IRQ pushes a new sample, it calls **`wake_up_interruptible(&wq)`**, which moves the sleeping process back to `TASK_RUNNING` on the scheduler's runqueue.
2. **Fixed Kernel Ring Buffer (16 Slots, Overrun-Safe):**
   - Just like your Unit 1.0.4 ring buffer, except here the **producer is a hard-IRQ `hrtimer`** and the **consumer is a process-context `read()`**.
   - We protect `head`, `tail`, and `count` with **`spin_lock_irqsave(&mdev->lock, flags)`**:
     - Why `_irqsave` instead of plain `spin_lock()`? Imagine `read()` holds plain `spin_lock(&mdev->lock)` on CPU 0, and **before it releases the lock, the `hrtimer` IRQ fires on the same CPU 0** and tries to acquire `spin_lock(&mdev->lock)`. Instant **self-deadlock**! `_irqsave` disables local interrupts while holding the lock and restores their previous state on unlock.
   - If the ring is full (`count == MOCK_RING_CAP`), the producer drops the oldest unread sample (`tail = (tail + 1) & MASK`) and increments an `overruns` counter so the newest real-time sensor reading always wins.

### 1.6 NVIDIA DRIVE OS Mapping (`dma-buf`/`dma_fence` → `NvSci`)
In automotive ADAS/AV pipelines (camera → ISP → GPU/DLA inference → planning), copying 8-megapixel frames through the CPU is impossible.
- Standard Linux solves zero-copy sharing across drivers with **`dma-buf`** (exporting a physical buffer handle across processes/devices) and **`dma_fence`** (asynchronous completion signaling without CPU busy-wait).
- **NVIDIA DRIVE OS (Orin / Thor)** builds its core zero-copy data plane on this exact mental model via the **NvSci** stack:
  - **`NvSciBuf`** = zero-copy cross-engine/cross-VM memory allocator & attribute reconciliation (backed by Linux `dma-buf` / carveouts / SMMU mappings on Linux VM, and QNX shared memory on Safety VM).
  - **`NvSciSync`** = hardware fence/syncpoint signaling between CPU, GPU, ISP, PVA, and DLA (analogous to `dma_fence` + hardware syncpoints).
  - **`NvSciIpc`** = deterministic intra-VM and inter-VM (IVC) messaging channel carrying buffer/fence descriptors.

---

## 2. Lab Plan (Honest QEMU Virtual Hardware Design)

> **Honesty Note:** Our custom DT node has no real silicon DMA controller or external IRQ wire. Instead of faking DMA badly, we exercise **real** `devm_ioremap()` + `readl()`/`writel()` on our `0x5f000000` `no-map` carveout and a **real** hard-IRQ `hrtimer` (at a QEMU-TCG-friendly **20 ms / 50 Hz** rate) waking a blocking `read()` wait queue—then read real upstream `request_threaded_irq` + DMA docs in Section 3.

### Step A — Build the Upgraded Driver (Mode 2: `TODO`)
In `~/automotive-labs/mod1_2/unit1_2_2/`:
1. Hand-type [Makefile](./Makefile), [mock_sensor_uapi.h](./mock_sensor_uapi.h), and [mock_sensor.c](./mock_sensor.c), filling in the **3 `TODO` blanks**:
   - `TODO 1`: Map the `reserved-memory` physical resource with `devm_ioremap()`.
   - `TODO 2`: Wake sleeping readers inside `mock_timer_cb()` with `wake_up_interruptible()`.
   - `TODO 3`: Acquire/release `mdev->lock` safely in `mock_read()` with `spin_lock_irqsave()` / `spin_unlock_irqrestore()`.
2. Cross-compile with clean WSL2 `$PATH` and verify `mock_sensor.ko` builds cleanly with zero warnings:
   ```bash
   cd ~/automotive-labs/mod1_2/unit1_2_2
   PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin make
   file mock_sensor.ko
   ```
   *(If you later need to rebuild from scratch, run `make clean` first.)*

### Step B — Write the Latency-Measuring Client (Mode 3: From Scratch!)
In `~/automotive-labs/mod1_2/unit1_2_2/`, hand-type [CMakeLists.txt](./CMakeLists.txt) and write **`sensor_cli.cpp` completely from scratch** (no starter code!):
- Open `/dev/mock_sensor` (use RAII `ScopedFd`).
- **Flush stale buffered samples first** (unless `--no-reset` is passed on the command line!): call `::ioctl(dev.get(), MOCK_SENSOR_IOC_RESET)`. *(Why? The 20 ms `hrtimer` starts at `insmod` and fills the 16-slot ring in 320 ms—without resetting first, sample #0 would be ~300 ms stale and bury real wakeup latency!)*
- Loop **50 times**:
  1. Call blocking `::read(fd, &sample, sizeof(sample))` (blocks ~20 ms per sample!).
  2. Immediately read userspace monotonic clock: `clock_gettime(CLOCK_MONOTONIC, &ts)` → convert to `uint64_t now_ns` (remember `static_cast<uint64_t>(ts.tv_sec) * 1'000'000'000ULL + static_cast<uint64_t>(ts.tv_nsec)` so `-Wconversion -Werror` passes cleanly!).
  3. Compute end-to-end delivery latency: `int64_t delta_us = static_cast<int64_t>(now_ns - sample.ktime_ns) / 1000;`. *(Because `mock_sensor.c` records the timer's scheduled expiry `hrtimer_get_expires_ns()` on `CLOCK_MONOTONIC`, `now_ns - sample.ktime_ns` captures timer delay + lock wait + wakeup + `copy_to_user`, just like `cyclictest`!)*
  4. Track `min_us`, `sum_us`, `max_us` (and record final `sample.overruns`).
- After the loop, print `samples=50 min_us=... avg_us=... max_us=... overruns=...`.
- Cross-compile with Buildroot's CMake toolchain:
  ```bash
  cd ~/automotive-labs/mod1_2/unit1_2_2
  cmake -B build-cli -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$HOME/automotive-labs/buildroot/output/host/share/buildroot/toolchainfile.cmake"
  cmake --build build-cli
  file build-cli/sensor_cli
  ```

### Step C — Run & Observe Inside QEMU ARM64
**WSL2 Terminal 1 (serve `unit1_2_2` over HTTP):**
```bash
cd ~/automotive-labs/mod1_2/unit1_2_2
python3 -m http.server 8000
```

**WSL2 Terminal 2 (boot QEMU ARM64 if not already running):**
```bash
IMG="$HOME/automotive-labs/buildroot/output/images"
DTB="$HOME/automotive-labs/mod1_1/unit1_1_3/virt-custom.dtb"

qemu-system-aarch64 \
  -M virt -cpu cortex-a53 -smp 2 -m 512M -nographic \
  -kernel "$IMG/Image" \
  -dtb "$DTB" \
  -append "rootwait root=/dev/vda console=ttyAMA0" \
  -drive file="$IMG/rootfs.ext4",if=none,format=raw,id=hd0 \
  -device virtio-blk-device,drive=hd0 \
  -netdev user,id=eth0 -device virtio-net-device,netdev=eth0
```

**Inside QEMU guest (log in as `root`):**
```sh
# 1. Remove Unit 1.2.1's module if still loaded
rmmod mock_sensor 2>/dev/null || true

# 2. Bring up eth0 and pull fresh binaries
ip addr show eth0 | grep -q "10.0.2." || udhcpc -i eth0
wget -O mock_sensor.ko http://10.0.2.2:8000/mock_sensor.ko
wget -O sensor_cli     http://10.0.2.2:8000/build-cli/sensor_cli
chmod +x sensor_cli

# 3. Load driver & verify MMIO + 20 ms hrtimer
insmod mock_sensor.ko
dmesg | tail -n 10    # Verify MMIO mapped 0x5f000000 (64 KiB) & 20 ms hrtimer started!

# 4. Run latency test (resets stale ring first, ~1.0 s for 50 x 20 ms)
./sensor_cli

# 5. Verify overrun tracking (wait 2 s after insmod so the 16-slot ring overflows)
sleep 2
./sensor_cli --no-reset   # Expect overruns > 0 and huge initial max_us (~300,000 us)!

# 6. Unload cleanly
rmmod mock_sensor && dmesg | tail -n 5
```

---

## 3. Structured Industry Codebase Reading Drill
Inspect your local Linux `6.12.27` tree (`~/automotive-labs/buildroot/output/build/linux-6.12.27/drivers/i2c/busses/i2c-stm32f7.c` around `stm32f7_i2c_probe()` / `devm_request_threaded_irq()`) and `Documentation/core-api/dma-api-howto.rst`:
1. In `i2c-stm32f7.c`, what work is done inside the hard-IRQ handler vs. the threaded-IRQ handler?
2. *(From `Documentation/core-api/dma-api-howto.rst`)* Why does streaming DMA require passing a direction (`DMA_FROM_DEVICE` vs `DMA_TO_DEVICE`) to `dma_map_single()` / `dma_sync_single_for_cpu()`?
3. What breaks if you use plain `spin_lock()` instead of `spin_lock_irqsave()` on a lock shared between `mock_read()` and the `hrtimer` callback?

## Answers (Code Read + Check):
1. 
2. 
3. 
