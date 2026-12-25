# Automotive Software Systems & Real-Time Engineering
## Complete Breadth Summary (Semesters 1 & 2 | Modules 1–10)

**Purpose:** A persistent handoff reference summarizing every topic, theory concept, math formula, standard, cloud-engineering anchor, and hands-on C lab completed across the 10-module breadth curriculum. Use this file as context when starting **Track 1: Real-Time Systems & OS / Hypervisor Engineering**.

**Environment Evolution:**
- Modules 1–7: C/C++ in `bookworm-slim` Linux Docker container on macOS
- Modules 8–10: Native **WSL Ubuntu** Linux environment (`gcc`, `gdb`, `perf`, etc.)

---

## Depth Legend

| Level | Meaning |
| :--- | :--- |
| **Conceptual / Awareness** | High-level mental model, vocabulary, and why it exists (no deep derivations or tooling mastery yet). |
| **Working / Lab-Verified** | Understands core mechanics and cloud analogies; built and ran a minimal single-file C simulator to observe behavior and edge cases. |
| **Math-Intuition Verified** | Understands key equations, bounds, and failure modes; verified edge cases in code (e.g., why sufficient bounds differ from exact tests). |

---

# Semester 1: Core Automotive Systems & Real-Time Foundations (Modules 1–6)

## Module 1: Hardware/OS Stack & RTOS Basics
- **Depth Achieved:** Working / Lab-Verified
- **Core Theory Covered:**
  - The automotive hardware-to-OS stack: MCUs/SoCs running RTOS vs. Linux/QNX.
  - Difference between general-purpose fair scheduling (optimizing throughput/average latency) and deterministic real-time scheduling (bounding worst-case latency).
  - Basic real-time OS scheduling policies in Linux (`SCHED_FIFO`).
- **Cloud Anchor:** Moving from cloud throughput/SLA averages to hard deadlines where a single tail-latency spike is a system failure.
- **Hands-On Lab:** Basic real-time scheduling experiments with `SCHED_FIFO`.

---

## Module 2: Scheduling, Concurrency & Priority Inversion
- **Depth Achieved:** Working / Lab-Verified
- **Core Theory Covered:**
  - Preemptive priority-based multitasking and shared mutex contention.
  - **Priority Inversion:** Low-priority task holds a mutex needed by a high-priority task, while a medium-priority task preempts the low-priority task—starving the high-priority task.
  - **Priority Inheritance:** Temporary priority boost of the lock-holding low-priority task to prevent preemption by medium-priority tasks.
  - Historical anchor: **Mars Pathfinder (1997)** priority inversion incident (Glenn Reeves post-mortem).
- **Cloud Anchor:** Lock contention / tail-latency cascades across thread pools, but deterministically fatal in hard real-time control loops.
- **Hands-On Lab:** Concurrency & priority inversion/inheritance simulation.

---

## Module 3: CAN Bus & In-Vehicle Networking
- **Depth Achieved:** Working / Lab-Verified
- **Core Theory Covered:**
  - Controller Area Network (CAN) broadcast bus topology with no built-in sender authentication or encryption.
  - **Non-destructive bit-wise arbitration:** Lower CAN ID = higher priority (`0` dominant bit wins over `1` recessive bit).
  - High-level awareness of CAN FD (expanded payload up to 64 bytes), Ethernet TSN, and service-oriented middleware (DDS / ROS 2).
- **Cloud Anchor:** Shared broadcast message bus with hardware-level priority arbitration and zero built-in auth.
- **Hands-On Lab:** CAN bus arbitration simulation.

---

## Module 4: Functional Safety, ASIL & Lockstep Hardware
- **Depth Achieved:** Working / Lab-Verified
- **Core Theory Covered:**
  - **Fail-Stop vs. Fail-Operational:** Cloud pods can crash and restart; a vehicle at 110 km/h must keep operating safely while a component is broken.
  - **ISO 26262 & ASIL Levels** (based on *Severity*, *Exposure*, *Controllability*):
    - `QM` (Quality Management — non-safety, e.g., infotainment)
    - `ASIL-A` (e.g., rear lights, wipers)
    - `ASIL-B` (e.g., headlights, backup camera)
    - `ASIL-C` (e.g., cruise control, active suspension)
    - `ASIL-D` (highest/life-critical, e.g., brakes, steering, airbags)
  - **Single Event Upsets (SEU):** Silent bit-flips caused by voltage spikes, aging silicon, or cosmic rays.
  - **Dual-Core Lockstep CPUs:** Main + Checker cores execute identical instructions (Checker delayed 1–2 clock cycles); a hardware comparator checks outputs every cycle and fires a fault interrupt on any 1-bit mismatch. *(Nuance learned: ISO 26262 mandates >99% hardware fault coverage for ASIL-D rather than lockstep by name; chipmakers use lockstep as the cleanest solution.)*
  - **Type-1 (Bare-Metal) Hypervisors & Freedom from Interference (FFI):** Consolidating QM (Linux) and ASIL (QNX) on one SoC with hardware-enforced:
    - Memory isolation (MMU/MPU stage-2 page tables)
    - Spatial & temporal CPU isolation (dedicated cores / time slices)
    - I/O & interrupt partitioning
- **Cloud Anchor:** Strict SLA banking ledger where every transaction is hardware-verified + bare-metal hypervisor isolation far stricter than container cgroups/namespaces.
- **Hands-On Lab (`lockstep_sim.c`):** Simulated Dual-Core Lockstep Brake Controller with bit-flip injection (`pressure ^= (1 << 5)`) at cycle 4, triggering hardware comparator mismatch and `SAFE STATE` handoff.

---

## Module 5: RMS Math & Foundational Papers (Liu & Layland, 1973)
- **Depth Achieved:** Math-Intuition Verified
- **Core Theory & Math Covered:**
  - Task model: execution time $C_i$ (WCET), period $T_i$ (with implicit deadline $D_i = T_i$), utilization $U_i = \frac{C_i}{T_i}$, total utilization $U = \sum_{i=1}^{n} \frac{C_i}{T_i}$.
  - **Rate Monotonic Scheduling (RMS):** Fixed-priority; shorter period = higher priority.
  - **Liu & Layland (1973) Utilization Bound:**
    $$U \le n(2^{1/n} - 1)$$
    - $n = 1 \rightarrow 100\%$
    - $n = 2 \rightarrow 82.8\%$
    - $n = 3 \rightarrow 78.0\%$
    - $n \to \infty \rightarrow \ln(2) \approx 69.3\%$
  - **Critical Instant:** Worst-case alignment where all tasks wake simultaneously.
  - **Sufficient vs. Necessary Distinction:** Passing $U \le \text{bound}$ guarantees schedulability; exceeding it is *inconclusive* and requires exact analysis.
  - **Earliest Deadline First (EDF):** Dynamic priority (closest deadline runs first); achieves $U \le 100\%$ mathematically, but adds runtime overhead and suffers from **cascade deadline misses (domino effect)** on overload.
- **Hands-On Labs (`rms_sim.c` & `rms_miss.c`):**
  - Discovered why a 3-task set above 78% can still be schedulable.
  - Fixed a subtle simulator loop-ordering bug (checking missed deadlines *before* releasing the next job so `abs_deadline` and `remaining` are not overwritten).
  - Reproduced the classic 90% utilization RMS failure: `Brake=(C=25, T=50)` and `Steer=(C=30, T=75)` missing at `t = 75 ms` with `5 ms` left.

---

## Module 6: From Theory to Production (Capstone Overview)
- **Depth Achieved:** Conceptual / Awareness
- **Core Theory Covered:**
  - **Response Time Analysis (RTA):** Exact fixed-point iteration checking whether worst-case response time $R_i \le D_i$, factoring in preemptions from higher-priority tasks and blocking time $B_i$:
    $$R_i^{(k+1)} = C_i + B_i + \sum_{j \in hp(i)} \left\lceil \frac{R_i^{(k)}}{T_j} \right\rceil C_j$$
  - **Harmonic Periods:** Choosing periods that are exact integer multiples (e.g., 10/20/40 ms) eliminates fragmentation and raises the safe RMS bound to **100%**.
  - **Deferrable Servers:** Wrapping aperiodic events in a periodic high-priority budget task so safety loops are never starved.
  - Why fixed-priority RMS remains the automotive default over EDF (predictable isolation during overloads).

---

# Semester 2: Vehicle Stack Breadth (Modules 7–10)

## Module 7: Control Theory & Vehicle Dynamics (PID & MPC)
- **Depth Achieved:** Working / Lab-Verified
- **Core Theory & Math Covered:**
  - Translating software targets into physical actuator commands (throttle, brake pressure, steering torque) against inertia, drag, wind, and road grade.
  - **PID Controller:**
    $$u_k = K_p e_k + K_i \sum_{j=0}^{k} e_j \Delta t + K_d \frac{e_k - e_{k-1}}{\Delta t}$$
    - **P (Proportional):** Immediate reaction to current error; alone leaves steady-state droop on sustained loads (e.g., uphill grade).
    - **I (Integral):** Accumulates past error to eliminate steady-state offset; requires **anti-windup clamping** during actuator saturation.
    - **D (Derivative):** Dampens overshoot and oscillation; production loops filter or compute D on measurement to avoid *derivative kick* and noise amplification.
  - **MPC (Model Predictive Control):** Predicts future trajectories over a horizon and optimizes constrained actuator inputs (e.g., tire grip and comfort bounds).
  - Production safety wrappers: plausibility checks, rate limiters, and driver-override arbitration.
- **Cloud Anchor:** PID ≈ autoscaler / AIMD congestion controller with memory; MPC ≈ predictive capacity planning with hard quota constraints.
- **Hands-On Lab (`pid_cruise.c`):** 1D longitudinal cruise-control plant (`20 Hz` loop) comparing:
  - Mode 0: P-only (persistent error on uphill + headwind)
  - Mode 1: Balanced PID + anti-windup (clean recovery)
  - Mode 2: Aggressive/underdamped PID (overshoot & oscillation)

---

## Module 8: Sensor Fusion & Perception Basics (Kalman Filters)
- **Depth Achieved:** Working / Lab-Verified (via simplified `kalman_tiny.c`)
- **Core Theory & Math Covered:**
  - Sensor trade-offs:
    - **Camera:** Rich semantics/lane lines; indirect depth; vulnerable to glare/darkness/rain.
    - **Radar:** Direct distance & relative velocity; weather-resilient; lower angular resolution, multipath ghost reflections.
    - **LiDAR:** Dense 3D point clouds & precise boundaries; high bandwidth/cost; degrades in heavy precipitation/contamination.
  - **Early vs. Mid-level/BEV vs. Late/Object-level fusion** trade-offs.
  - Prerequisites before fusion: **time synchronization** and **spatial (extrinsic) calibration**.
  - **Kalman Filter Predict → Update Cycle:**
    - **Predict:** Project state forward using physics/motion model; uncertainty ($P$) grows by process noise ($Q$).
    - **Update:** Blend prediction with incoming reading ($z$) using **Kalman Gain ($K$)** balancing $P$ vs. sensor noise ($R$):
      $$K = \frac{P}{P + R}, \qquad \hat{x} = \hat{x} + K(z - \hat{x}), \qquad P = (1 - K)P$$
  - **Outlier gating** (e.g., $3\sigma$ innovation gate) to reject bogus spikes like radar ghost reflections.
  - Awareness of EKF/UKF for non-linear polar coordinates and curved paths, plus **ISO/PAS 8800:2024** for AI safety.
- **Cloud Anchor:** Statistically weighted health/telemetry aggregation + dead-reckoning forecast across asynchronous, noisy monitoring probes with Z-score outlier rejection.
- **Hands-On Labs:**
  - `kalman_fusion.c` (full 2-state `[pos, vel]` async camera/radar simulator with dropout & ghost-spike gating).
  - `kalman_tiny.c` (minimal 35-line stationary 1D wall fusion demonstrating `trust`, `est_var`, `Q`, and `R` intuitively).

---

## Module 9: Automotive Cybersecurity (ISO/SAE 21434)
- **Depth Achieved:** Working / Lab-Verified
- **Core Theory Covered:**
  - Why legacy CAN broke when cars gained 4G/5G, Bluetooth, Wi-Fi, USB, and OTAs (**infotainment-to-CAN pivot**).
  - Four layered defenses:
    1. **Network Segmentation & Gateways:** Isolating TCU/infotainment from safety domains via gateways, VLANs, and allow-lists.
    2. **Secure Boot (Root of Trust):** Immutable Boot ROM verifies **ARM Trusted Firmware (TF-A) / Secure Boot at EL3** → U-Boot/UEFI → Hypervisor (EL2) / OS (EL1), plus **anti-rollback** checks.
    3. **Hardware Security Module (HSM):** Isolated tamper-resistant chip/core storing keys and performing signing/verification *without exposing raw keys to software* (protects **integrity & authenticity**, not just encryption).
    4. **SecOC (Secure Onboard Communication):** Appends a **Freshness Value (FV)** (anti-replay) and a **truncated MAC** (integrity/authenticity) without encrypting the payload (keeping latency low and debug readable).
  - Standards & compliance awareness: **ISO/SAE 21434**, **UNECE R155/R156** (CSMS/SUMS), **TARA** (Threat Analysis & Risk Assessment → CAL 1–4), **CIAs** (Cybersecurity Interface Agreements), and constant-time MAC comparisons.
- **Cloud Anchor:** Verified container image signing from silicon (Secure Boot), on-die KMS/Vault (HSM), VPC subnets/security groups (Segmentation), and compact HMAC + nonce signing (SecOC).
- **Hands-On Lab (`secoc_sim.c`):** Plain C CAN frame verification lab (using a toy keyed hash stand-in for AES-128-CMAC/HMAC-SHA256) comparing Legacy CAN vs. SecOC ON—blocking both a **spoofed 100% brake frame** (`DROP: BAD MAC`) and a **replayed valid frame** (`DROP: REPLAY`), while only updating `last_fv` *after* MAC verification passes.

---

## Module 10: SOTIF (ISO 21448) & Validation Testing
- **Depth Achieved:** Working / Lab-Verified
- **Core Theory Covered:**
  - Three-standard safety split:
    - **ISO 26262:** Hardware/software **faults**
    - **ISO/SAE 21434:** Malicious **attacks**
    - **ISO 21448 (SOTIF):** **Functional insufficiencies & foreseeable misuse** when hardware and code work as built (e.g., glare, rain, white truck against bright sky).
  - **SOTIF 4-Area Matrix:** Area 1 (Known-Safe), Area 2 (Known-Unsafe), Area 3 (Unknown-Unsafe), Area 4 (Unknown-Safe). Goal: shrink Areas 2 & 3 to acceptable residual risk.
  - **X-in-the-Loop (XiL) Testing Pyramid:**
    - `MIL` (Model) → `SIL` (Software/massive cloud sweeps) → `PIL` (Processor) → `HIL` (Real ECU + RT simulator) → `VIL` (Whole vehicle + virtual actors).
  - Standards & open-source tooling awareness: **ISO 21448:2022**, **ISO/PAS 8800:2024**, **ISO 34503** ODD taxonomy, **ASAM OpenODD 1.0.0**, **ASAM OpenSCENARIO DSL 2.2.0**, and **CARLA 1.0**.
- **Cloud Anchor:** ML/business-logic evaluation under real-world distribution shift + CI/CD pyramid from fast unit/integration tests to staging hardware and canary fleet monitoring.
- **Hands-On Lab (`sotif_aeb_sim.c`):** Fault-free AEB simulator across 5 scenarios comparing Baseline (`cam && rad`), Naive Fix (`cam || rad`), and SOTIF ODD-Aware mitigation (showing the residual phantom-brake trade-off when `Glare + strong ghost` mimics `Glare + white truck`).

---

# Breadth Readiness & Handoff to Track 1

With Modules 1–10 complete, you have **solid breadth across the full automotive stack** and a working mental model of:
- OS/Scheduling (`SCHED_FIFO`, priority inversion, RMS, Liu & Layland, RTA)
- Safety & Isolation (ISO 26262, ASIL-D, Lockstep, Type-1 Hypervisors, FFI)
- Networking & Security (CAN arbitration, SecOC, HSM, Secure Boot, ISO/SAE 21434)
- Autonomy & Validation (PID/MPC, Kalman Filters, SOTIF 4-Area Matrix, XiL pyramid)

## Next Step: Track 1 (Real-Time Systems & OS / Hypervisor Engineering)
In your new conversation, you are ready to go deep (hands-on in WSL Ubuntu + QEMU) on:
1. **ARMv8 & SoC Hardware Literacy** (EL0–EL3, MMU/SMMU, GICv3/vGIC, DMA, MMIO)
2. **Boot Chain & Image Tooling** (TF-A, U-Boot/UEFI, Buildroot, Yocto 5.0/6.0 LTS)
3. **Embedded Linux Kernel, `PREEMPT_RT` & Latency Tracing** (`ftrace`, `perf`, `cyclictest`, `rtla`, char/platform drivers)
4. **RTOS & Hypervisors** (QNX SDP 8.0 / FreeRTOS / Zephyr, KVM/QEMU, Xen, Bao, VirtIO/VFIO)