# Unit 1.4.3 — Hands-On Multi-Domain Isolation & Fault Containment Lab

> **Track:** Track 1 · **Module:** 1.4 (Type-1 Hypervisors, VirtIO, SMMU & Mixed-Criticality Isolation)
> **Status:** Pre-generated README *(exact QEMU launch scripts & guest RT/stress harnesses will be authored when we reach Module 1.4)*
> **Goal:** Empirically *feel* both cross-VM interference and Freedom from Interference (FFI) by running two side-by-side **x86_64 QEMU-KVM (L2) guests** on your WSL2 `/dev/kvm` host—plus an **ARM64 QEMU TCG** EL2/vGIC architectural check.

---

## 1. WSL2 Virtualization Design (Why This Split Works Cleanly)

- **Important WSL2 Fact:** WSL2 itself is already a Hyper-V **L1** guest, so QEMU-KVM inside WSL2 is **L2** (fast and reliable via your confirmed `/dev/kvm`). Trying to boot L3 nested KVM inside L2 is fragile—we avoid that trap completely.
- **No `virtio-vsock` Trap:** `virtio-vsock` is strictly guest-to-host and WSL2 omits `/dev/vhost-vsock`. Instead, we connect **Guest A ↔ Guest B** directly over pure-userspace **`virtio-net` (`-netdev socket,listen=... / connect=...`)** (zero root/TAP bridge pain!) plus optional **`ivshmem-plain`** backed by `/dev/shm` for cross-guest shared memory!
- **RAM Budget on 16 GB Host:** Two minimal Linux guests at **512 MB RAM each** (~1 GB total) fit effortlessly inside your 7.4 GiB WSL2 RAM!

---

## 2. Lab Plan

### Part A — Two-Domain Mixed-Criticality Isolation Lab (Fast x86_64 QEMU-KVM via `/dev/kvm`)
1. Launch two minimal Linux QEMU-KVM guests (`guestA` = Safety/RT partition, `guestB` = QM/Infotainment partition), connected over `-netdev socket` (`virtio-net`) and separate serial/SSH ports.
2. **Domain A (Safety/RT):** Runs your audited `SCHED_FIFO` + `mlockall` periodic control loop (or `cyclictest`) logging per-tick wakeup latency.
3. **Domain B (QM/Infotainment):** Runs `stress-ng` (CPU + RAM + block I/O flood), network packet blasts over `virtio-net`, and deliberate daemon crashes / kernel panic (`echo c > /proc/sysrq-trigger`).
4. **Compare Two Pinning Regimes:**
   - **Regime 1 (Broken Isolation — Shared Unpinned CPUs):** Run both QEMU processes on the same host CPU cores (`taskset -c 2-3`). Watch Domain B's stress blow up Domain A's p99/max latency!
   - **Regime 2 (Partitioned CPUs — Disjoint Pinning):** Pin Domain A exclusively to host cores `4-5` and Domain B to host cores `6-7` (`taskset`). Re-run Domain B's `stress-ng` flood **and** trigger a deliberate kernel panic in Domain B!
5. **Observe:**
   - Domain B panicking/dying has **zero crash impact** on Domain A (spatial isolation).
   - Disjoint CPU pinning dramatically cuts Domain A's tail latency—while documenting residual shared-L3-cache/memory-bus + Windows/Hyper-V host scheduling caveats honestly!

### Part B — ARM64 EL2 & vGIC Architectural Inspection (QEMU ARM64 TCG)
Boot your Module 1.1 ARM64 QEMU image with hardware virtualization extensions enabled in TCG:
```bash
qemu-system-aarch64 -M virt,virtualization=on,gic-version=3 -cpu cortex-a57 -smp 2 -m 512M -nographic ...
```
Inspect early kernel boot messages:
```sh
dmesg | grep -iE "EL2|hyp|kvm|gic"
```
Confirm the kernel reports starting CPUs at **EL2** (`All CPU(s) started at EL2`) and initializes GICv3 / Hyp mode. *(Strictly functional/architectural inspection—never run latency benchmarks under TCG.)*

---

## 3. Check Questions
1. In Regime 1 vs. Regime 2, what happened to Domain A's p99 and max latency when Domain B flooded CPU/I/O, and why didn't Domain B's kernel panic crash Domain A?
2. Why did we use `-netdev socket` (`virtio-net`) + `ivshmem-plain` instead of `virtio-vsock` to connect Domain A and Domain B?
3. What did `dmesg` show in Part B that proves QEMU booted Linux into ARMv8 **EL2** instead of EL1?

## Answers:
1. 
2. 
3. 
