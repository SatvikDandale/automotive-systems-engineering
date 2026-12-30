# Unit 1.4.2 — PCIe Essentials, VirtIO Virtqueues vs. Passthrough (VFIO / SR-IOV)

> **Track:** Track 1 · **Module:** 1.4 (Type-1 Hypervisors, VirtIO, SMMU & Mixed-Criticality Isolation)
> **Status:** Active (Self-Contained Theory + Data-Structure Primer + Upstream `virtio_ring.c` Reading Drill)
> **Goal:** Build working literacy in **PCIe (BDF, BARs, MSI-X)**, understand the **Split Virtqueue** data structure and end-to-end VirtIO I/O call chain, compare **VFIO/SMMU + SR-IOV passthrough** against **VirtIO**, and read real Linux VirtIO ring code (`drivers/virtio/virtio_ring.c`).

---

## 1. Part A — 15-Minute PCIe Primer (Self-Contained)

In Module 1.1–1.2, you learned that ARM SoC internal peripherals (UART, watchdog, CAN) are described statically in a **Device Tree (`.dts`)**. High-speed pluggable or SoC-attached accelerators (Ethernet NICs, NVMe SSDs, GPUs, radar/camera PCIe switches) use **PCI Express (PCIe)** instead, which is **self-discoverable** at boot:

1. **BDF (`Bus:Device.Function`, e.g., `00:04.0`):**
   - Every PCIe endpoint has a unique hardware address: `Bus` (0–255), `Device` (0–31), `Function` (0–7).
   - **Connection to Unit 1.4.1 (SMMU):** On PCIe, the hardware stamps the device's BDF as its unforgeable **Requester ID / `StreamID`** on every DMA packet!
2. **Configuration Space & BARs (Base Address Registers):**
   - At boot, firmware/OS probes every BDF's 4 KB **Config Space** (Vendor ID, Device ID, Class).
   - **BARs (`BAR0`–`BAR5`)** are config-space registers that tell the OS: *"Give me a 64 KB MMIO window for my control registers."* The OS assigns a physical address into the BAR, then maps it with `ioremap()` just like Module 1.2!
3. **MSI / MSI-X (Message-Signaled Interrupts):**
   - Legacy PCI used shared physical IRQ wires (slow, noisy).
   - **MSI-X** replaces wires with **DMA writes**: the OS writes an address (the GICv3 ITS / x86 APIC address) and a data value (IRQ vector #) into the device's MSI-X table (up to 2,048 independent vectors—e.g., 1 per network queue or 1 per VM!).
   - When a packet arrives, the NIC simply issues a 32-bit PCIe memory write to that address → GICv3 triggers the exact IRQ on the exact target core!

---

## 2. Part B — How Guests Access Devices: Passthrough vs. SR-IOV vs. VirtIO

| Approach | Mechanism | Latency / Throughput | Multi-Guest Sharing | Typical Automotive Use |
|---|---|---|---|---|
| **Direct Passthrough (VFIO + SMMU)** | Assign entire physical PCIe function directly to **one** VM; SMMU locks its DMA (`StreamID`) to that VM's RAM | Near-native (**0 VM-exits** on data path) | **No** (1 device → 1 VM) | Dedicated ADAS accelerator, dedicated NIC |
| **PCIe SR-IOV** | One physical NIC/GPU splits in silicon into 1 **Physical Function (PF)** (owned by Hypervisor/Dom0) + multiple hardware **Virtual Functions (VFs)**, each with its own BDF & `StreamID` passed through via VFIO+SMMU | Near-native | **Yes** (fixed hardware slices) | Shared multi-GbE automotive Ethernet, hardware vGPU |
| **Para-Virtualized VirtIO** | Guest driver (frontend) + Host backend share lock-free **virtqueues** in RAM + doorbell notifications | Slight VM-exit + ring/copy overhead | **Yes** (flexible software sharing) | `virtio-net`, `virtio-blk`, `virtio-gpu`, `virtio-snd`, `virtio-can`, `virtio-console` |

**Why VirtIO beats full hardware emulation (e.g., emulating a real Intel `e1000` NIC):**
Emulating a real hardware NIC forces **dozens of MMIO traps (VM-exits)** per packet as the guest pokes legacy registers one by one. **VirtIO** is **para-virtualized**—the guest *knows* it is in a VM, batches descriptors into shared RAM, and rings **one** doorbell (or zero doorbells under heavy load!).

---

## 3. Part C — Data Structures First: The Split Virtqueue

Before reading Linux's `virtio_ring.c`, understand the **3-part data structure** sitting in shared Guest RAM (allocated by the guest driver, mapped and read directly by the host/hypervisor):

> **Anchor to Unit 1.0.4:** A Split Virtqueue is literally the production kernel version of the lock-free SPSC ring buffer (`head`/`tail` + memory barriers) you built in Unit 1.0.4—except the **producer** is the Guest OS (EL1) and the **consumer** is the Host/Hypervisor backend (EL2 / QEMU)!

```text
  1. Descriptor Table (array of N entries — describes actual data buffers in Guest RAM)
     +-------+----------------+------+-------------------------+------+
     | Index | addr (GPA/IPA) | len  | flags (NEXT / WRITE)    | next |
     +-------+----------------+------+-------------------------+------+
     |   0   | 0x4100_0000    |  14  | VRING_DESC_F_NEXT       |  1   | ──┐ (chained
     |   1   | 0x4100_2000    | 1500 | 0 (read-only for host)  |  -   | ◀─┘  packet!)
     |   2   | ...            | ...  | ...                     | ...  |
     +-------+----------------+------+-------------------------+------+

  2. Available Ring (Guest WRITES → Host READS)
     "Hey Host, I put a new descriptor chain starting at index 0!"
     +-------+-------+----------------------------+
     | flags |  idx  | ring[0]=0, ring[1]=...,    |  ← Guest increments `idx` LAST!
     +-------+-------+----------------------------+

  3. Used Ring (Host WRITES → Guest READS)
     "Hey Guest, I finished processing descriptor chain 0 (wrote `len` bytes)!"
     +-------+-------+------------------------------------------+
     | flags |  idx  | ring[0]={id:0, len:1514}, ring[1]=...,   |  ← Host increments `idx` LAST!
     +-------+-------+------------------------------------------+
```

**Why 3 tables instead of 1 simple ring?**
- **Scatter-Gather (`VRING_DESC_F_NEXT`):** A single network packet often lives in 2 non-contiguous buffers (e.g., 14-byte header + 1500-byte payload). Instead of copying them into one contiguous buffer, Descriptor 0 sets `VRING_DESC_F_NEXT` and `next = 1`—chaining them zero-copy!
- **Out-of-Order Completion (`Used Ring`):** A disk (`virtio-blk`) may finish request #5 before request #2. Because the Used Ring records `{id, len}` explicitly, the host can complete descriptors in *any* order.

---

## 4. End-to-End Call Chain: One VirtIO Packet Transmit (Guest → Host → Done)

Trace a single network packet sent by Guest Linux (`virtio-net`):

1. **Guest fills descriptors (`virtqueue_add_split`):**
   - Allocates free slots (e.g., Descriptor `0` → header, Descriptor `1` → payload, chained via `VRING_DESC_F_NEXT`).
   - Writes the head index `0` into `avail->ring[avail->idx % N]`.
2. **Write Memory Barrier (`virtio_wmb()`):**
   - **CRITICAL:** Forces the CPU to make the Descriptor Table entries and `avail->ring[...]` **globally visible in RAM BEFORE** updating `avail->idx`!
   - *(Without `virtio_wmb()`, CPU out-of-order stores could let the Host see the incremented `avail->idx` first and read stale/garbage descriptor addresses!)*
3. **Guest publishes (`avail->idx++`):**
   - One atomic-like monotonically increasing 16-bit counter tells the host new work is ready.
4. **Doorbell Check & Kick (`virtqueue_kick_prepare_split` → `virtqueue_kick`):**
   - Guest checks if the Host actually *wants* a wakeup notification (if the Host is already busy polling the ring, it sets `VRING_USED_F_NO_NOTIFY` / updates `avail_event` to suppress redundant kicks!).
   - If a kick IS needed: Guest writes the queue number to a special **Doorbell MMIO register** (in the VirtIO PCI BAR).
   - That MMIO write intentionally causes a **Stage-2 fault → VM-exit into EL2 / Host QEMU**!
5. **Host backend drains the Available Ring:**
   - Host wakes up, reads `avail->ring[last_avail_idx]`, walks the descriptor chain (`0 → 1`), translates each Guest `IPA → Host VA`, and transmits the packet.
6. **Host returns completion via the Used Ring:**
   - Writes `{id: 0, len: ...}` into `used->ring[...]`, issues a write memory barrier, increments `used->idx`.
7. **Host injects a virtual IRQ (via vGIC / MSI-X):**
   - If Guest hasn't suppressed interrupts, Host triggers a virtual IRQ into Guest EL1.
   - Guest ISR wakes up, reads `used->ring[...]`, frees Descriptors `0` and `1` back to its free list, and hands the completed skb/buffer back to the OS!

---

## 5. NVIDIA DRIVE OS (Orin / Thor) Mapping
- **Shared low/medium-rate services (console, storage, diagnostics, network):** DRIVE OS Hypervisor uses **VirtIO** (`virtio-blk`, `virtio-net`, `virtio-console`) where a privileged Storage/Network Server VM runs the physical driver and exposes virtual devices to Guest VMs over shared memory + hypervisor doorbells.
- **High-bandwidth / latency-critical accelerators (GPU, DLA, CSI camera, 10GbE):** Assigned directly via **SMMU passthrough / hardware virtualization slices** (zero VM-exit on the hot data path), with cross-VM zero-copy buffers passed via **`NvSciBuf` / `NvSciSync`**.

---

## 6. Structured Industry Codebase Reading Drill (Bootlin Elixir)
Open **Bootlin Elixir** (`https://elixir.bootlin.com/linux/latest/source/drivers/virtio/virtio_ring.c`) and search for these exact 2 functions (ignore the `packed` virtqueue variants—stick strictly to **`_split`**!):

1. **`virtqueue_add_split()`** — look for:
   - `VRING_DESC_F_NEXT` (how descriptors are chained)
   - `avail = vq->split.avail_idx_shadow & (vq->split.vring.num - 1);`
   - `virtio_wmb(vq->weak_barriers);` right before `vq->split.vring.avail->idx = ...`
2. **`virtqueue_kick_prepare_split()`** — look for:
   - `virtio_mb(vq->weak_barriers);`
   - `VRING_USED_F_NO_NOTIFY` and `vring_need_event(...)` (how VirtIO avoids a VM-exit on every packet!)

---

## 7. Check Questions (Code Read + Architecture)
1. In `virtqueue_add_split()`, why **must** `virtio_wmb()` sit *between* writing the descriptor/available ring entry and updating `avail->idx`? What exact bug happens if you remove it?
2. How does `virtqueue_kick_prepare_split()` avoid triggering an expensive **VM-exit doorbell** on every single packet under heavy network load?
3. Explain why a Split Virtqueue uses **three** tables (Descriptor, Available, Used) instead of one single ring buffer.
4. When would an automotive architect choose **VFIO + SMMU passthrough** (or SR-IOV) over **VirtIO**—and when is VirtIO the better choice?

## Answers:
1. 
2. 
3. 
4. 
