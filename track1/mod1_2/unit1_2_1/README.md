# Unit 1.2.1 — Out-of-Tree Platform/Char Driver & Device Tree Binding (`/dev/mock_sensor`)

> **Track:** Track 1 · **Module:** 1.2 (Linux Kernel Internals, Drivers & `PREEMPT_RT`)
> **Status:** Pre-generated README *(exact `Kbuild`/driver C scaffold will be written when we reach Module 1.2)*
> **Goal:** Cross-compile and load your first out-of-tree ARM64 Linux kernel module (pure C), bind it automatically to your Unit 1.1.3 `"auto,mock-sensor"` Device Tree node, expose `/dev/mock_sensor`, and talk to it from C++17 userspace.

---

## 1. Mental Model & Theory

1. **Kernel Space Rules (No Safety Net!):**
   - **Pure C** (no C++, no libc, no floating point).
   - **Tiny kernel stack** (8–16 KB): never put large arrays on the stack.
   - **No memory protection between modules and core kernel:** one bad pointer dereference panics the entire OS (contrast this with QNX in Module 1.3!).
   - Never dereference a userspace pointer directly—always use `copy_to_user()` / `copy_from_user()`.
2. **Platform Driver + Device Tree Matching:**
   - Your module registers a `struct platform_driver` with an `of_match_table` listing `{ .compatible = "auto,mock-sensor" }`.
   - When the kernel sees that matching node in the DTB, it automatically invokes your `probe(struct platform_device *pdev)` callback!
3. **`miscdevice` Character Device:**
   - The cleanest way to expose `/dev/mock_sensor` with a `struct file_operations` table (`open`, `read`, `write`, `unlocked_ioctl`).
   - Managed allocations (`devm_kzalloc`, etc.) auto-clean up if `probe()` fails or the device is removed—zero leak paths.

**Cloud Anchor:** Think of `file_operations` as implementing an HTTP/gRPC handler interface (`read`, `ioctl`) inside the kernel, while `of_match_table` is dependency injection triggered by hardware config (the Device Tree).

---

## 2. Lab Plan (WSL2 Host → QEMU ARM64 Target)

### Step A — Out-of-Tree Kbuild Setup (Mode 1: Guided Hand-Type)
In `~/automotive-labs/mod1_2/mock_sensor/`:
- Hand-type a ~6-line `Makefile` pointing `KDIR` to your Unit 1.1.1 Buildroot kernel build directory (`output/build/linux-*/`) with `ARCH=arm64 CROSS_COMPILE=...`.
- Hand-type `mock_sensor.c` (~80–100 lines):
  - `of_match_table` matching `"auto,mock-sensor"`
  - `probe()` registering `/dev/mock_sensor` via `misc_register()` and logging with `dev_info()`
  - `read()` returning a synthetic struct/counter via `copy_to_user()`
  - `unlocked_ioctl()` letting userspace reset or configure the sensor

### Step B — Load & Verify Inside QEMU ARM64
1. Copy `mock_sensor.ko` into your QEMU guest (via rootfs overlay, 9p/virtio mount, or SCP).
2. Inside QEMU:
   ```sh
   insmod mock_sensor.ko
   dmesg | tail -n 10        # Confirm probe() fired from Device Tree!
   ls -l /dev/mock_sensor
   ```
3. **Mode 2 (`TODO`):** Hand-type a small C++17 userspace client (`sensor_cli.cpp`, reusing `ScopedFd` from Unit 1.0.1!) that opens `/dev/mock_sensor`, calls `read()` and `ioctl()`, and prints the readings.
4. Unload cleanly (`rmmod mock_sensor`) and verify `remove()` ran in `dmesg` with zero warnings.

### Step C — Fault Injection (Safe)
Change the `compatible` string in `of_match_table` to `"auto,wrong-name"`, rebuild and `insmod`—observe that `module_init` succeeds, yet `probe()` **never runs** and `/dev/mock_sensor` is never created. Revert back.

---

## 3. Structured Industry Codebase Reading Drill (Bootlin Elixir)
Open **Bootlin Elixir** (`elixir.bootlin.com/linux/latest/source/`) and read **`drivers/watchdog/sbsa_gwdt.c`** (~350 lines) *or* **`drivers/watchdog/dw_wdt.c`**:
1. Where is `of_match_table` defined, and what exact `compatible` string triggers `probe()`?
2. How does the driver avoid memory/resource leaks on error paths inside `probe()` (`devm_*` helpers)?
3. How does it map its hardware register block from the Device Tree into a kernel virtual pointer?

## Answers (Code Read + Check):
1. 
2. 
3. 
