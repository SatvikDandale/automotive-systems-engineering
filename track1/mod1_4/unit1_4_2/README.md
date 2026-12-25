# Unit 1.4.2 — PCIe Essentials, VirtIO Virtqueues vs. Passthrough (VFIO / SR-IOV)

> **Track:** Track 1 · **Module:** 1.4 (Type-1 Hypervisors, VirtIO, SMMU & Mixed-Criticality Isolation)
> **Status:** Pre-generated README *(structured Bootlin Elixir reading drill + VirtIO ring walkthrough)*
> **Goal:** Build working literacy in **PCIe (BDF, BARs, MSI-X)**, compare **hardware passthrough (VFIO + IOMMU/SMMU + PCIe SR-IOV)** against **para-virtualized VirtIO** (`virtio-net`/`blk`/`gpu`), and read real Linux VirtIO ring code (`drivers/virtio/virtio_ring.c`).

---

## 1. Mental Model & Theory

### Part A — 15-Minute PCIe Primer (Just What Systems Engineers Need)
Unlike fixed Device Tree peripherals, PCIe devices are **self-discoverable**:
- **BDF (`Bus:Device.Function`, e.g., `00:04.0`):** Unique hardware address of each PCIe function (visible in `lspci`).
- **BARs (Base Address Registers):** Config-space registers telling the OS/hypervisor the physical MMIO address ranges and sizes the device needs.
- **MSI / MSI-X:** Message-Signaled Interrupts—instead of physical IRQ wires, a PCIe device triggers an interrupt by writing a magic value to a GIC/APIC memory address (cleanly routed per-queue and per-VM!).

### Part B — How Guests Access Devices: Passthrough vs. VirtIO
| Approach | Mechanism | Latency / Throughput | Multi-Guest Sharing | Typical Automotive Use |
|---|---|---|---|---|
| **Direct Passthrough (VFIO + SMMU)** | Assign entire physical PCIe function directly to one VM; SMMU locks its DMA to that VM's RAM | Near-native (zero VM-exit on data path) | **No** (1 device → 1 VM) | Dedicated ADAS accelerator, dedicated NIC |
| **PCIe SR-IOV** | One physical NIC/GPU splits in silicon into hardware **Virtual Functions (VFs)**, each passed through via VFIO+SMMU | Near-native | **Yes** (fixed HW slices) | High-bandwidth Ethernet, shared automotive GPU (vGPU) |
| **Para-Virtualized VirtIO** | Guest driver + Host backend share lock-free **virtqueues** (Descriptor + Available + Used rings in RAM) + doorbell kicks | Slight VM-exit / ring-copy overhead | **Yes** (flexible software sharing) | `virtio-net`, `virtio-blk`, `virtio-gpu`, `virtio-snd`, `virtio-can` |

**Connection to Unit 1.0.4:** A VirtIO **virtqueue** is literally the production kernel version of the lock-free ring buffer + memory barriers you built in Unit 1.0.4—except the producer is a guest VM (EL1) and the consumer is the hypervisor/host (EL2)!

---

## 2. Structured Industry Codebase Reading Drill (Bootlin Elixir)
Open **Bootlin Elixir** (`https://elixir.bootlin.com/linux/latest/source/`) and read **`drivers/virtio/virtio_ring.c`**, focusing specifically on `virtqueue_add_split()` and `virtqueue_kick_prepare_split()` / `virtqueue_kick()`:

Answer these **3 concrete trace questions**:
1. In `virtqueue_add_split()`, how does the guest driver chain scatter-gather buffers in the **Descriptor Table** (`VRING_DESC_F_NEXT`) and publish the head index into the **Available Ring** (`avail->ring` + `avail->idx`)?
2. Look for `virtio_wmb()` in `virtqueue_add_split()` — **why** must that write memory barrier sit *between* writing the descriptor/ring entry and updating `avail->idx`?
3. How does `virtqueue_kick_prepare_split()` (e.g., `VRING_USED_F_NO_NOTIFY` / event index) avoid firing an expensive **VM-exit doorbell** on every single packet under heavy load?

---

## 3. Check Questions (Plus Code Read)
1. *(From code read above — Q1)*
2. *(From code read above — Q2)*
3. *(From code read above — Q3)*
4. When would an automotive architect choose **VFIO + SMMU passthrough** (or SR-IOV) over **VirtIO**—and when is VirtIO the better choice?

## Answers:
1. 
2. 
3. 
4. 
