# Unit 1.2.1 — Out-of-Tree Platform/Char Driver & Device Tree Binding (`/dev/mock_sensor`)

> **Track:** Track 1 · **Module:** 1.2 (Linux Kernel Internals, Drivers & `PREEMPT_RT`)
> **Goal:** Cross-compile and load your first out-of-tree ARM64 Linux kernel module (pure C against Linux `6.12.27`), bind it automatically to your Unit 1.1.3 `"auto,mock-sensor"` Device Tree node, expose `/dev/mock_sensor`, and talk to it from C++17 userspace.
> **Files in this directory:**
> - [README.md](./README.md) — Theory, Data Structures First, DRIVE OS mapping, step-by-step commands & code read
> - [Makefile](./Makefile) — Mode 1: Out-of-tree ARM64 Kbuild Makefile
> - [mock_sensor_uapi.h](./mock_sensor_uapi.h) — Shared kernel/userspace IOCTL & payload ABI header
> - [mock_sensor.c](./mock_sensor.c) — Mode 1: Guided hand-type platform + `miscdevice` driver
> - [CMakeLists.txt](./CMakeLists.txt) — Buildroot ARM64 CMake build for userspace CLI
> - [sensor_cli.cpp](./sensor_cli.cpp) — Mode 2 (`TODO`): C++17 RAII `ScopedFd` client for `/dev/mock_sensor`

---

## 0. Module 1.2 Overview — What This Module Is About

In **Module 1.1**, you built the **platform** (Buildroot Linux `6.12.27`, U-Boot Secure Boot/FIT, your custom Device Tree with `reserved-memory` at `0x5f000000` + `auto,mock-sensor`, and Yocto). In **Module 1.2**, you finally step **inside the Linux kernel (EL1)** to see how real automotive drivers work—and *why* Linux struggles with hard real-time tail latency until you lock, trace, and benchmark it properly.

| Unit | What You Build / Do | Core Skill You Leave With |
|---|---|---|
| **1.2.1** | First out-of-tree ARM64 `.ko` driver (`/dev/mock_sensor`) + C++17 client | Platform driver binding via Device Tree, `miscdevice`, `copy_to_user`, `container_of` |
| **1.2.2** | Map `0x5f000000` MMIO + 20 ms `hrtimer` + ring buffer + wait queue | Real `ioremap`/`readl`/`writel`, hard vs. threaded IRQ rules, DMA coherency & DRIVE OS `NvSci` |
| **1.2.3** | `std::mutex` warm-up, integer-µs RTA solver & 8 ms spinlock hazard vs. `mutex` | Kernel locking (`spinlock_t`/`rt_mutex`/`raw_spinlock_t`/RCU), `PREEMPT_RT`, blocking-time math |
| **1.2.4** | `trace-cmd` (`ftrace`), TCG-safe `perf` & deliberate NULL-deref Oops decode | Pinpointing latency spikes without `printf` and decoding crash PC offsets to C lines |
| **1.2.5** | `cyclictest` noise floor, `SCHED_FIFO` + `mlockall` harness & `pytest` report | Running honest, defensible RT tail-latency benchmarks (`min`/`p50`/`p95`/`p99`/`max`) |

**Why this matters for automotive (and DRIVE OS):** Before contrasting monolithic Linux against the **QNX microkernel (Module 1.3)** and **Type-1 hypervisors (Module 1.4)**, you need hands-on feel for Linux's driver model, crash blast radius, locking hazards, and `ftrace` forensics.

---

## 1. Mental Model & Theory

### 1.1 Kernel Space Rules (Zero Safety Net!)
When your code runs inside EL1 kernel space (as a `.ko` module):
- **Pure C only:** No C++, no libc (`printf`/`malloc`), no floating-point math (FP/NEON registers are not saved/restored across kernel entries unless explicitly requested).
- **Tiny stack (8–16 KB):** Never allocate big structs or arrays on the kernel stack; allocate dynamically (`devm_kzalloc`).
- **Shared address space:** There is **no memory protection** between your driver and the core Linux kernel. One wild pointer or `NULL` dereference in EL1 causes a **Kernel Oops/Panic** (we will contrast this directly against QNX userspace drivers in Module 1.3!).
- **User/Kernel boundary (`__user`):** Never dereference a userspace pointer directly in `read()`/`write()`/`ioctl()`. Always use **`copy_to_user()`** / **`copy_from_user()`**, which safely handle page faults and ARM64 PAN (Privileged Access Never).

### 1.2 Platform Driver + Device Tree Matching
Embedded SoC peripherals (watchdogs, SPI, I2C, custom sensors) are not self-discoverable like PCIe or USB devices. Instead:
1. Your Device Tree (`virt-custom.dtb` from Unit 1.1.3) declares a node with `compatible = "auto,mock-sensor";`.
2. Your kernel module registers a `struct platform_driver` with `.of_match_table` containing `{ .compatible = "auto,mock-sensor" }`.
3. When you run `insmod mock_sensor.ko`, the Linux driver core matches the string against the live Device Tree and **automatically invokes your `probe(struct platform_device *pdev)` callback**!
4. When you run `rmmod mock_sensor`, the core calls **`remove(struct platform_device *pdev)`** *(note: in Linux 6.11+, `.remove` returns `void`, not `int`)*.

**Cloud Anchor:** Think of `of_match_table` as dependency injection triggered by a hardware manifest (the Device Tree), and `struct file_operations` as an RPC handler vtable (`open`, `read`, `unlocked_ioctl`) registered under `/dev/mock_sensor`.

### 1.3 `miscdevice` & `devm_*` (Simple Versions!)
- **`miscdevice` = Shortcut for creating one `/dev/...` file:**
  In Linux, every device file needs a `(major, minor)` ID (run `ls -l /dev/` and you'll see two numbers like `10, 123` instead of a file size). Registering a classic char device takes ~25 lines of boilerplate (`alloc_chrdev_region`, `cdev_init`, `cdev_add`, `class_create`, `device_create`).
  `miscdevice` shares **major number `10`** with all simple drivers and picks a free minor number for you—so exposing `/dev/mock_sensor` is literally **4 lines**:
  ```c
  mdev->misc.minor = MISC_DYNAMIC_MINOR;
  mdev->misc.name  = "mock_sensor";   // creates /dev/mock_sensor
  mdev->misc.fops  = &mock_fops;      // connects read()/ioctl() handlers
  misc_register(&mdev->misc);
  ```
- **`devm_*` = Automatic cleanup (like Go `defer` or C++ `std::unique_ptr`):**
  Without `devm_`, every `kzalloc()` or `ioremap()` in `probe()` needs a matching `kfree()` / `iounmap()` on *every* `if (err) goto fail_...;` path AND inside `remove()`.
  With `devm_kzalloc(&pdev->dev, ...)`, the kernel records *"this allocation belongs to `pdev->dev`."* If `probe()` returns an error—or when `rmmod` finishes `remove()`—the kernel **automatically frees it for you**.
  *(One gotcha: `misc_register()` has no `devm_` version, so we still call `misc_deregister(&mdev->misc)` inside `remove()`.)*

### 1.4 Data Structures First (`file_operations` & `container_of` With Numbers!)
*(Skim this once, then **jump straight to Step A**—seeing these live in `mock_sensor.c` makes them click fast!)*

1. **`struct file_operations` = Plain-C interface / vtable:**
   C has no `class` or `virtual`, so Linux stores function pointers in a struct:
   ```c
   static const struct file_operations mock_fops = {
       .owner          = THIS_MODULE,
       .read           = mock_read,   // called on userspace read(fd, ...)
       .unlocked_ioctl = mock_ioctl,  // called on userspace ioctl(fd, ...)
   };
   ```
   When your C++ client calls `::read(fd, ...)`, the kernel simply invokes `mock_fops.read(...)`.

2. **`container_of` = Pointer subtraction to get the outer struct back:**
   We embed `struct miscdevice` *inside* our own `struct mock_sensor_dev`:
   ```text
   Address 0x1000:  struct mock_sensor_dev  (mdev)
   ┌───────────────────────────────┐
   │ 0x1000: struct device *dev    │  (8 bytes)
   │ 0x1008: struct miscdevice misc│  <-- filp->private_data points HERE (0x1008)!
   │ ...                           │
   │ 0x1040: u32 seq               │
   │ 0x1044: u32 step              │
   └───────────────────────────────┘
   ```
   When `mock_read(struct file *filp, ...)` is called by the kernel, it only hands us `filp->private_data` (address **`0x1008`**, pointing to `misc`). We want **`0x1000`** (`mdev`) so we can read `mdev->seq` and `mdev->step`!
   **`container_of(0x1008, struct mock_sensor_dev, misc)`** simply does:
   `0x1008 - offsetof(struct mock_sensor_dev, misc)` = `0x1008 - 8` = **`0x1000`**!
   *(Why do it this way instead of allocating `misc` separately? One allocation, zero extra pointer dereference, and every Linux driver in existence uses this exact idiom.)*

### 1.5 NVIDIA DRIVE OS Mapping
On **NVIDIA DRIVE OS (Orin / Thor)**, Tegra SoC peripherals assigned to the Linux VM (camera deserializers, SPI/I2C controllers, watchdogs, GPIOs) follow this exact pattern: a **Tegra Device Tree** (`nvidia,tegra234-*` / `nvidia,tegra264-*`) binds to Linux `platform_driver` modules exposing `/dev/*` or V4L2/IIO interfaces. By contrast, safety-critical peripherals on DRIVE OS's **QNX Safety VM** are driven by userspace **Resource Managers** (which you will build in Module 1.3), and hard real-time safety monitoring runs on the **Functional Safety Island (FSI)** Cortex-R52 cores.

---

## 2. Fast Host-to-QEMU File Transfer (3-Second Loop!)

Instead of rebuilding Buildroot's `rootfs.ext4` on every `.c` edit, use QEMU's built-in user-mode NAT (`10.0.2.2` is always your WSL2 host!):

**WSL2 Terminal 1 (serve your lab folder over HTTP on port 8000):**
```bash
mkdir -p ~/automotive-labs/mod1_2/unit1_2_1
cd ~/automotive-labs/mod1_2/unit1_2_1
python3 -m http.server 8000
```

**WSL2 Terminal 2 (boot QEMU ARM64 with your Unit 1.1.3 custom DTB + 2 CPUs):**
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
*(Remember from Unit 1.1.3: `-smp 2 -m 512M` matches `virt-custom.dtb`!)*

**Inside QEMU guest (once logged in as `root`):**
```sh
# Bring up eth0 via DHCP if not already up:
ip addr show eth0 | grep -q "10.0.2." || udhcpc -i eth0
# Pull fresh binaries anytime in <1 second:
wget -O mock_sensor.ko http://10.0.2.2:8000/mock_sensor.ko
wget -O sensor_cli     http://10.0.2.2:8000/build-cli/sensor_cli
chmod +x sensor_cli
```

---

## 3. Lab Plan (WSL2 Host → QEMU ARM64 Target)

### Step A — Out-of-Tree ARM64 Kernel Module (Mode 1: Guided Hand-Type)
In `~/automotive-labs/mod1_2/unit1_2_1/`:
1. Hand-type [Makefile](./Makefile), [mock_sensor_uapi.h](./mock_sensor_uapi.h), and [mock_sensor.c](./mock_sensor.c).
2. Cross-compile against your Buildroot Linux `6.12.27` tree:
   ```bash
   export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
   make
   file mock_sensor.ko
   modinfo mock_sensor.ko
   ```
   **Verify:** `file` shows `ELF 64-bit LSB relocatable, ARM aarch64`, and `modinfo` shows `alias: of:N*T*Cauto,mock-sensor` and `vermagic: 6.12.27 SMP preempt mod_unload aarch64`.

### Step B — Build C++17 Userspace Client (Mode 2: `TODO`)
In `~/automotive-labs/mod1_2/unit1_2_1/`:
1. Hand-type [CMakeLists.txt](./CMakeLists.txt) and [sensor_cli.cpp](./sensor_cli.cpp), filling in the **3 `TODO` blanks** (opening `/dev/mock_sensor`, calling `::read()`, and calling `::ioctl()` with `MOCK_SENSOR_IOC_RESET`).
2. Cross-compile with Buildroot's CMake toolchain:
   ```bash
   cmake -B build-cli -G Ninja \
     -DCMAKE_TOOLCHAIN_FILE="$HOME/automotive-labs/buildroot/output/host/share/buildroot/toolchainfile.cmake"
   cmake --build build-cli
   file build-cli/sensor_cli
   ```

### Step C — Load, Bind & Exercise Inside QEMU ARM64
Inside QEMU (after pulling `mock_sensor.ko` and `sensor_cli` via `wget`):
```sh
insmod mock_sensor.ko
dmesg | tail -n 10        # Observe: probe() fired automatically from DT node!
ls -l /dev/mock_sensor
./sensor_cli              # Read 3 samples, IOCTL reset, read again!
rmmod mock_sensor
dmesg | tail -n 5         # Observe: remove() ran cleanly, /dev/mock_sensor gone!
ls -l /dev/mock_sensor    # Should say: No such file or directory
```

### Step D — Safe Fault Injection (DT Binding Mismatch)
1. Change `.compatible = "auto,mock-sensor"` to `.compatible = "auto,wrong-name"` in `mock_sensor.c` (with `.driver.name = "mock_sensor_drv"`, **not** `"mock_sensor"`—otherwise Linux's `platform_match()` fallback matches `pdev->name` against `drv->name` even when `.compatible` fails!). Rebuild (`make`), pull into QEMU, and `insmod mock_sensor.ko`.
2. **Observe:** `insmod` succeeds (`lsmod` shows `mock_sensor`), **yet `probe()` NEVER fires** and `/dev/mock_sensor` is never created!
3. Run `rmmod mock_sensor`, revert `.compatible` back to `"auto,mock-sensor"`, and rebuild.

---

## 4. Structured Industry Codebase Reading Drill
Inspect your local Linux `6.12.27` tree (`~/automotive-labs/buildroot/output/build/linux-6.12.27/drivers/watchdog/sbsa_gwdt.c`) — or view it on Bootlin Elixir (`elixir.bootlin.com/linux/v6.12.27/source/drivers/watchdog/sbsa_gwdt.c`):
1. Where is `of_match_table` defined in `sbsa_gwdt.c`, and what exact `compatible` string triggers `sbsa_gwdt_probe()`?
2. How does `sbsa_gwdt_probe()` map its hardware register block from the Device Tree into a kernel `void __iomem *` pointer, and what accessor functions (`readl`/`writel` family) does it use to touch those registers?
3. How does `sbsa_gwdt_probe()` avoid leaking allocations or mapped MMIO regions if a later step in `probe()` fails?

## Answers (Code Read + Check):
1. 
2. 
3. 
