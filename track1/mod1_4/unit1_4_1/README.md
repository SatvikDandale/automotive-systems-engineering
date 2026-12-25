# Unit 1.4.1 — ARMv8 EL2 Hypervisor Internals & The Four FFI Isolation Pillars

> **Track:** Track 1 · **Module:** 1.4 (Type-1 Hypervisors, VirtIO, SMMU & Mixed-Criticality Isolation)
> **Status:** Pre-generated README *(architecture + comparison unit feeding directly into VirtIO & multi-domain labs in 1.4.2–1.4.3)*
> **Goal:** Upgrade Module 4's conceptual Freedom from Interference (FFI) into exact silicon enforcement mechanisms (**CPU partitioning, Stage-2 page tables, vGIC, SMMU**) and compare the three production automotive hypervisor stacks (**QNX Hypervisor 8.0**, **Xen**, **KVM/QEMU**).

---

## 1. Mental Model & Theory

Modern automotive cockpit/ADAS SoCs consolidate an **ASIL-B/D safety domain** (instrument cluster, safety monitor) and a **QM infotainment domain** (Android Automotive / Linux) onto **one chip**. A **Type-1 bare-metal hypervisor** running at **ARMv8 EL2** enforces **ISO 26262 Freedom from Interference (FFI)** across **four hardware pillars**—plus one hidden fifth vector:

| Pillar | Hardware Mechanism | What Interference It Stops |
|---|---|---|
| **1. CPU Partitioning** | Static vCPU-to-pCPU pinning (or time-partitioned scheduler) | QM guest spinning 100% CPU cannot starve ASIL guest's RT deadlines. |
| **2. Memory Isolation** | ARMv8 **Stage-2 Page Tables** (`VA → IPA → PA`, controlled only by EL2) | Even a rooted/compromised QM Linux kernel (EL1) cannot read or write ASIL physical RAM. |
| **3. Interrupt Virtualization** | **GICv3 / vGIC** (EL2 routes physical IRQs & injects virtual IRQs) | QM IRQ storms or misconfigured interrupt controllers cannot mask/delay ASIL interrupts. |
| **4. DMA Containment** | **SMMU / IOMMU** (translates/blocks peripheral bus DMA addresses) | Compromised QM driver cannot program a GPU/NIC/DMA controller to overwrite ASIL RAM directly. |
| *(5. Hidden Vector)* | **Shared L2/L3 Cache & DRAM Bandwidth** (cache coloring / MPAM / QoS) | Even with pillars 1–4, a QM memory flood can evict ASIL cache lines and inflate tail latency! |

### Production Automotive Hypervisor Comparison
- **QNX Hypervisor 8.0:** Built on the QNX 8.0 microkernel + dedicated **SMMU manager (`smmuman`)** service. The **Safety** variant supports certified **Design Safe State** transitions (ISO 26262 ASIL-D, IEC 61508). Dominant in production digital cockpits.
- **Xen:** Thin Type-1 hypervisor separating a privileged **Dom0** control domain from unprivileged **DomU** guests (Yocto, Android, FreeRTOS/Zephyr). Widely used in open-source automotive stacks (EPAM / AGL / Xen on ARM).
- **KVM / QEMU:** Turns the Linux kernel itself into a Type-1/hybrid hypervisor (`kvm.ko` at EL2) with QEMU providing userspace device emulation and VFIO/VirtIO/vGPU plumbing. Fast ecosystem, larger TCB (Linux kernel) so harder to certify to high ASIL without extra safety architecture.

---

## 2. Architecture Whiteboard Drill (Before Coding in 1.4.2–1.4.3)
Sketch on paper (or in your notes below) a single ARMv8 SoC running **Guest A (ASIL QNX Cluster)** on Cores 0–1 and **Guest B (QM Linux IVI)** on Cores 2–7:
1. Label EL0, EL1, EL2, and EL3.
2. Draw the two address translation paths: CPU load/store (`VA → IPA → PA` via Stage-1 + Stage-2 MMU) vs. NIC/GPU DMA (`IOVA → PA` via SMMU).
3. Mark the exact failure point if Guest B's Linux kernel is rooted and tries (a) a direct memory pointer attack, and (b) a rogue DMA attack.

---

## 3. Check Questions
1. Why is ARMv8 Stage-2 MMU isolation **insufficient** for ISO 26262 FFI on its own without an SMMU?
2. Even if Guest A and Guest B are statically pinned to **disjoint** CPU cores with Stage-2 + SMMU enabled, how can a noisy workload in Guest B still increase Guest A's p99.9 latency?
3. Why does **QNX Hypervisor for Safety** have a much smaller Trusted Computing Base (TCB) to certify than **KVM/Linux**?

## Answers:
1. 
2. 
3. 
