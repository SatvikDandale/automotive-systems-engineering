# Unit 1.2.2 — MMIO, Interrupts (Hard vs. Threaded IRQs), Wait Queues & DMA Coherency

> **Track:** Track 1 · **Module:** 1.2 (Linux Kernel Internals, Drivers & `PREEMPT_RT`)
> **Status:** Pre-generated README *(exact driver extensions will be authored when we reach this unit)*
> **Goal:** Upgrade `/dev/mock_sensor` to map real `reserved-memory` (`memremap`/`ioremap`) and drive blocking userspace reads via a kernel `hrtimer` + wait queue, master hard vs. threaded IRQ rules and DMA coherency, and gain cockpit **DRM/vGPU** breadth.

---

## 1. Mental Model & Theory

1. **MMIO Access (`ioremap` / `readl` / `writel`):**
   - The kernel cannot dereference physical peripheral addresses directly once the MMU is on—`devm_ioremap_resource()` maps a Device Tree `reg` block into kernel virtual space (`void __iomem *`).
   - Always use `readl()`/`writel()` (not raw pointer dereferences) so compiler volatility *and* ARM64 hardware barriers (`dsb`/`dmb`) are respected.
2. **Interrupt Context vs. Process Context (Golden Rule!):**
   - **Hard IRQ (Top Half):** Runs in **atomic interrupt context**—there is NO current process to put to sleep! Calling anything that can sleep (`mutex_lock()`, `msleep()`, `kmalloc(..., GFP_KERNEL)`, `copy_to_user()`) inside a hard IRQ crashes or deadlocks the kernel.
   - **Threaded IRQ (`request_threaded_irq`) / Softirq / Workqueue (Bottom Half):** Hard IRQ just acknowledges hardware, grabs minimal data, and returns `IRQ_WAKE_THREAD`; the real work runs in a schedulable kernel thread (`irq/<num>-...`) that *can* sleep and be prioritized!
3. **Wait Queues:** Let a userspace `read()` block cleanly (`wait_event_interruptible`) until an IRQ/timer pushes new sensor data and calls `wake_up_interruptible()`.
4. **DMA & Cache Coherency:**
   - Peripherals read/write physical RAM directly, bypassing CPU L1/L2 caches!
   - **Coherent DMA (`dma_alloc_coherent`):** Uncached or hardware-coherent buffer (simple, great for descriptor rings like VirtIO/Ethernet).
   - **Streaming DMA (`dma_map_single` + `dma_unmap_single`):** Keeps normal cached RAM for big payloads (camera/radar frames) and explicitly flushes/invalidates CPU caches at handoff boundaries.
5. **Cockpit Display / GPU Breadth (DRM & vGPU):**
   - Automotive instrument clusters & IVI use Linux **DRM/KMS** (Direct Rendering Manager / Kernel Mode Setting) for framebuffers, scanout planes, and vsync—and virtualized GPUs (**virtio-gpu** / hardware **SR-IOV vGPU**) when multiple VMs share one SoC GPU.

---

## 2. Lab Plan (Honest QEMU Virtual Hardware Design)

> **Honesty Note:** Our custom Device Tree node has no real silicon DMA engine or external IRQ wire. Rather than faking DMA APIs poorly, we exercise **real** `reserved-memory` mapping + **real** atomic-context `hrtimer` + wait-queue wakeups in code, and trace real `request_threaded_irq` + `dma_alloc_coherent` in upstream Linux via Bootlin Elixir.

### Step A — Map `reserved-memory` + Add `hrtimer` Event Producer (Mode 1 & Mode 2 `TODO`)
Extend `mock_sensor.c`:
1. Look up your Unit 1.1.3 `reserved-memory` DT region and map it via `memremap(..., MEMREMAP_WB)` (or `ioremap()` if you set `no-map;` in Unit 1.1.3's DT node), writing a structured header + ring metadata into it.
2. Start a kernel **`hrtimer`** firing at a **QEMU-TCG-friendly period of 20 ms (50 Hz)** *(1 kHz / 1 ms would be drowned out by QEMU TCG jitter!)*.
3. Inside the `hrtimer` callback (which runs in **hard-IRQ atomic context!**):
   - Capture `ktime_get_ns()` timestamp and increment sample sequence number.
   - Push into a tiny kernel ring buffer protected by `spin_lock_irqsave()`.
   - Call `wake_up_interruptible(&dev->read_wq)`.
4. In `mock_sensor_read()`: block on `wait_event_interruptible()` until data is ready, then `copy_to_user()` the timestamped sample.

### Step B — Verify Blocking Wakeup from Userspace (Mode 3: From Scratch)
Update your C++17 userspace client to loop 50 times calling `read()` on `/dev/mock_sensor`, computing `now_ns - sample.kernel_ts_ns` (event delivery latency from timer fire → userspace return), and printing min/avg/max.

---

## 3. Structured Industry Codebase Reading Drill (Bootlin Elixir)
Open **Bootlin Elixir** (`elixir.bootlin.com/linux/latest/source/`) and inspect **`drivers/i2c/busses/i2c-stm32f7.c`** (uses both `devm_request_threaded_irq()` and DMA):
1. What work is done in the hard-IRQ handler vs. the threaded-IRQ handler?
2. Why does streaming DMA require calling `dma_sync_single_for_cpu()` / `dma_map_single()` with a direction (`DMA_FROM_DEVICE` vs `DMA_TO_DEVICE`)?
3. What breaks if you forget `spin_lock_irqsave()` and use plain `spin_lock()` on a lock shared between `read()` and a hard IRQ handler?

## Answers (Code Read + Check):
1. 
2. 
3. 
