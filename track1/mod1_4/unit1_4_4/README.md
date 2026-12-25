# Unit 1.4.4 — Track 1 Synthesis Checkpoint (Engineering-Only Capstone A & Gate 1.4)

> **Track:** Track 1 · **Module:** 1.4 (Final Track 1 Checkpoint)
> **Status:** Pre-generated README *(no portfolio polish or demo video—pure SDE2/SDE3 engineering proof & adversarial review)*
> **Goal:** Pull together everything from Modules 1.0–1.4 into an automated multi-domain verification harness, trace proof, compact **FMEA** (+ FTA/STPA contrast), and a live **Staff-Level Design Review Defense** before graduating to Track 2.

---

## 1. Engineering Proof Artifacts (Scratch-Friendly, Zero Fluff)

1. **Automated `pytest` Jitter Verification Harness:**
   - Drives your Unit 1.4.3 Domain A (RT) + Domain B (QM stress + fault) setup across 3 regimes: (a) Idle, (b) Unpinned Shared CPUs under stress, (c) Disjoint Pinned CPUs under stress + Domain B crash.
   - Outputs a clean summary table (**min, p50, p99, p99.9, max** µs), verifies `clock_getres` and CPU pinning, and flags if Domain A exceeds a defined jitter threshold in Regime (c).
   - Includes a 5-line **Methodology & Caveats** note explicitly acknowledging WSL2 L2 + shared L3 cache / DRAM bandwidth limits vs. bare-metal SoC testing.
2. **Trace Proof of Fault Containment:**
   - One captured `ftrace` (`trace-cmd`) or QNX Momentics trace confirming Domain A's periodic schedule stayed intact during Domain B stress/failure.
3. **Compact FMEA Table (4–5 Concrete Failure Modes):**
   Fill in this engineering table for your mixed-criticality SoC architecture:

   | # | Failure Mode | Potential Effect on Safety Domain (Domain A) | Detection Mechanism | Hardware / OS Containment Control | Design Safe State |
   |---|---|---|---|---|---|
   | 1 | QM guest (Domain B) OOM / kernel panic | *(fill in)* | *(fill in)* | *(fill in)* | *(fill in)* |
   | 2 | Compromised QM driver programs rogue DMA | *(fill in)* | *(fill in)* | *(fill in)* | *(fill in)* |
   | 3 | Unpinned IRQ storm or driver spinlock hold on RT core | *(fill in)* | *(fill in)* | *(fill in)* | *(fill in)* |
   | 4 | RT control daemon hangs silently (deadlock) | *(fill in)* | *(fill in)* | *(fill in)* | *(fill in)* |
   | 5 | QM memory-bandwidth flood evicts shared L3 cache | *(fill in)* | *(fill in)* | *(fill in)* | *(fill in)* |

4. **5-Minute Standards Breadth — FMEA vs. FTA vs. STPA:**
   - **FMEA (Bottom-Up):** Starts from component failure modes ("what if SMMU fails / driver panics?") → traces effect up to system hazard.
   - **FTA (Fault Tree Analysis — Top-Down):** Starts from a top-level hazard ("unintended braking loss") → decomposes into AND/OR fault gates (single-point vs. dual-point faults).
   - **STPA (Systems-Theoretic Process Analysis):** Finds hazards caused by **unsafe control actions** even when *no hardware component failed* (directly bridges into Module 10 SOTIF!).

---

## 2. Gate 1.4 — Staff-Level Design Review Defense (Track 1 Graduation)
Before we unlock **Track 2 (Middleware & In-Vehicle Architecture)**, I will challenge you adversarially on:
1. **End-to-End VirtIO I/O Trace:** Walk through one packet/block read from guest driver → virtqueue descriptor + barrier → doorbell/VM-exit → host backend → vGIC virtual IRQ injection.
2. **ISO 26262 FFI Defense:** Why Stage-2 MMU alone fails FFI without SMMU + temporal/bandwidth controls.
3. **FMEA & Benchmark Audit:** I will try to poke holes in your FMEA controls and latency numbers—you defend or refine them like an SDE2/SDE3 in a real architecture review!
