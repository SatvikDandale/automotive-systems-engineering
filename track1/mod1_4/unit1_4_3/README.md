# Unit 1.4.3 — Hands-On Multi-Domain Isolation & Fault Containment Lab

> **Track:** Track 1 · **Module:** 1.4 (Type-1 Hypervisors, VirtIO, SMMU & Mixed-Criticality Isolation)
> **Status:** Active *(Audited by cold subagent — all Alpine netboot, 9p, `next_ns` catch-up, SMT, and `-snapshot` traps fixed)*
> **Goal:** Empirically *feel* both cross-VM interference and Freedom from Interference (FFI) by running two side-by-side **x86_64 QEMU-KVM (L2) guests** on your WSL2 `/dev/kvm` host—connected over `virtio-net`—plus an **ARM64 QEMU TCG** EL2/vGIC architectural check.

---

## 1. WSL2 Virtualization Design *(Overview Only — No Commands to Run Here)*

- **Why L2 x86_64 KVM (Not L3 Nested KVM):** WSL2 itself is a Hyper-V **L1** guest, so `qemu-system-x86_64 -enable-kvm` inside WSL2 is **L2** (fast and reliable via `/dev/kvm`). Note that `taskset` inside WSL2 pins QEMU to **WSL2 L1 vCPUs**, not bare-metal pCPUs—Hyper-V's L0 scheduler can still introduce residual noise under Windows 11 host load.
- **Two Guests, Zero Disk-Image Pain:** We boot both **Domain A (Safety/RT)** and **Domain B (QM/Infotainment)** from a tiny ~15 MB **Alpine Linux `virt` netboot kernel + initramfs** running in RAM (`tmpfs`), sharing a read-only host folder via `virtio-9p` so our statically linked `rt_domain_a` binary appears immediately inside Domain A—zero SSH/cloud-init setup, and zero disk corruption when we deliberately **kernel-panic Domain B**!
- **Cross-VM `virtio-net` (`-netdev socket`):** Connects Domain A (`eth1`) ↔ Domain B (`eth1`) directly in userspace with zero root/TAP bridge setup.
- **RAM Budget:** Two 512 MB VMs = 1 GB total (easily fits in your 7.4 GiB WSL2 RAM).

---

## 2. Lab Steps (Complete Copy-Paste Commands)

### Step A — Check WSL2 CPU Topology, Download Alpine `virt` & Build Static `rt_domain_a` (WSL2)
Hand-type [rt_domain_a.cpp](./rt_domain_a.cpp) into `~/automotive-labs/mod1_4/unit1_4_3/rt_domain_a.cpp`, then run:
```bash
mkdir -p ~/automotive-labs/mod1_4/unit1_4_3/share
cd ~/automotive-labs/mod1_4/unit1_4_3

# 1. Verify >= 8 WSL2 vCPUs and check SMT sibling pairing (CORE column)
nproc && lscpu -e=CPU,CORE,SOCKET

# 2. Build statically linked RT probe (runs on musl/Alpine with zero library deps)
g++ -std=c++17 -O2 -static -Wall -Wextra -Wconversion -Werror \
  rt_domain_a.cpp -o share/rt_domain_a -pthread
file share/rt_domain_a

# 3. Download tiny Alpine 3.21 virt kernel + initramfs (~15 MB total)
wget -q --show-progress \
  http://dl-cdn.alpinelinux.org/alpine/v3.21/releases/x86_64/netboot/vmlinuz-virt \
  http://dl-cdn.alpinelinux.org/alpine/v3.21/releases/x86_64/netboot/initramfs-virt
ls -lh vmlinuz-virt initramfs-virt share/rt_domain_a
```

---

### Step B — Regime 1: Broken Temporal Isolation (Shared Host CPUs `2-3`)
Open **two WSL2 terminals** (`Terminal A` for Domain A, `Terminal B` for Domain B).
> **Order matters:** Always start **Terminal A first** and wait 1–2 seconds for it to bind `127.0.0.1:12340` before starting Terminal B!

**Terminal A (Domain A — pinned to host vCPUs `2-3`, listens on `127.0.0.1:12340` for `virtio-net`):**
```bash
cd ~/automotive-labs/mod1_4/unit1_4_3
taskset -c 2-3 qemu-system-x86_64 \
  -enable-kvm -cpu host -smp 2 -m 512M -nographic \
  -kernel vmlinuz-virt -initrd initramfs-virt \
  -append "console=ttyS0 ip=dhcp modules=loop,squashfs alpine_repo=http://dl-cdn.alpinelinux.org/alpine/v3.21/main modloop=http://dl-cdn.alpinelinux.org/alpine/v3.21/releases/x86_64/netboot/modloop-virt" \
  -netdev user,id=wan0 -device virtio-net-pci,netdev=wan0 \
  -netdev socket,id=vmlink,listen=127.0.0.1:12340 \
  -device virtio-net-pci,netdev=vmlink,mac=52:54:00:00:00:01 \
  -virtfs local,path="$PWD/share",mount_tag=hostshare,security_model=none,readonly=on
```

**Terminal B (Domain B — wait 1–2s after Terminal A; ALSO pinned to the SAME vCPUs `2-3`):**
```bash
cd ~/automotive-labs/mod1_4/unit1_4_3
taskset -c 2-3 qemu-system-x86_64 \
  -enable-kvm -cpu host -smp 2 -m 512M -nographic \
  -kernel vmlinuz-virt -initrd initramfs-virt \
  -append "console=ttyS0 ip=dhcp modules=loop,squashfs alpine_repo=http://dl-cdn.alpinelinux.org/alpine/v3.21/main modloop=http://dl-cdn.alpinelinux.org/alpine/v3.21/releases/x86_64/netboot/modloop-virt" \
  -netdev user,id=wan0 -device virtio-net-pci,netdev=wan0 \
  -netdev socket,id=vmlink,connect=127.0.0.1:12340 \
  -device virtio-net-pci,netdev=vmlink,mac=52:54:00:00:00:02
```

**Inside Domain A** (login as `root`, no password):
```sh
modprobe 9pnet_virtio && modprobe 9p
mkdir -p /mnt/host && mount -t 9p -o trans=virtio,version=9p2000.L hostshare /mnt/host
ip link set eth1 up && ip addr add 10.0.0.1/24 dev eth1
# Idle baseline first (Domain B idle):
/mnt/host/rt_domain_a
```

**Inside Domain B** (login as `root`, no password):
```sh
ip link set eth1 up && ip addr add 10.0.0.2/24 dev eth1
ping -c 3 10.0.0.1    # Confirm cross-VM virtio-net link works!

# Start continuous CPU + memory-churn noisy-neighbor flood:
for i in 1 2 3 4; do yes > /dev/null & done
(while true; do dd if=/dev/zero of=/dev/shm/churn bs=1M count=64 2>/dev/null; done) &
```

**Back inside Domain A** (while Domain B is flooding the SAME host vCPUs `2-3`):
```sh
/mnt/host/rt_domain_a
```
*(Record `min`, `p50`, `p99`, `p99.9`, `max`, `missed_deadlines` — watch tail latency explode under Regime 1!)*

Power off both guests (`poweroff` or `Ctrl+A` then `X`) before Regime 2.

---

### Step C — Regime 2: Disjoint CPU Pinning (`4-5` vs `6-7`) + Kernel Panic Containment
Relaunch with **disjoint** host vCPU cores (**start Terminal A first**, wait 1–2s, then start Terminal B):
- **Terminal A (Domain A):** Change `taskset -c 2-3` → **`taskset -c 4-5`** (same command otherwise).
- **Terminal B (Domain B):** Change `taskset -c 2-3` → **`taskset -c 6-7`** (same command otherwise).

1. **Inside Domain A:**
   ```sh
   modprobe 9pnet_virtio && modprobe 9p
   mkdir -p /mnt/host && mount -t 9p -o trans=virtio,version=9p2000.L hostshare /mnt/host
   ```
2. **Inside Domain B** — enable `sysrq` *before* starting the flood, then arm a 4-second delayed **Kernel Panic** alongside the flood:
   ```sh
   echo 1 > /proc/sys/kernel/sysrq
   for i in 1 2 3 4; do yes > /dev/null & done
   (while true; do dd if=/dev/zero of=/dev/shm/churn bs=1M count=64 2>/dev/null; done) &
   (sleep 4; echo c > /proc/sysrq-trigger) &
   ```
3. **Immediately inside Domain A:** Run `/mnt/host/rt_domain_a` (runs ~10 seconds — Domain B will panic halfway through!).
4. **Observe:**
   - **Domain B** prints a full Linux **Kernel Panic** and freezes dead.
   - **Domain A** completes all 1,000 ticks with **zero interruption** and dramatically tighter p99/max latency than Regime 1! *(Residual jitter still exists from shared L3 cache, DRAM bus, and Windows 11/Hyper-V L1 scheduling—document honestly!)*

Power off both guests (`Ctrl+A` then `X`).

---

### Step D — Part B: ARM64 EL2 & vGIC Architectural Inspection (QEMU ARM64 TCG)
Boot your Module 1.1 Buildroot ARM64 kernel with hardware virtualization enabled (`virtualization=on,gic-version=3` and **`-snapshot`** so `rootfs.ext4` stays completely untouched):
```bash
qemu-system-aarch64 \
  -M virt,virtualization=on,gic-version=3 \
  -cpu cortex-a57 -smp 2 -m 512M -nographic -snapshot \
  -kernel ~/automotive-labs/buildroot/output/images/Image \
  -drive file=~/automotive-labs/buildroot/output/images/rootfs.ext4,if=none,format=raw,id=hd0 \
  -device virtio-blk-device,drive=hd0 \
  -append "root=/dev/vda console=ttyAMA0"
```
Inside ARM64 QEMU (login `root`):
```sh
dmesg | grep -iE "EL2|hyp|kvm|gic"
```
*(Verify you see `CPU: All CPU(s) started at EL2` and `GICv3` initialization! Exit with `poweroff` or `Ctrl+A` then `X`.)*

---

## 3. Check Questions
1. Compare your **Regime 1 (shared vCPUs `2-3`)** vs. **Regime 2 (disjoint vCPUs `4-5` vs `6-7`)** numbers (`p50`, `p99`, `p99.9`, `max`, `missed_deadlines`). Why did Regime 2 still have non-zero jitter even on disjoint cores?
2. Why didn't `echo c > /proc/sysrq-trigger` (full kernel panic in Domain B) crash Domain A?
3. What exact `dmesg` lines in Part B proved QEMU booted your ARM64 kernel at **EL2** with **GICv3**?

## Answers:
1. 
2. 
3. 
