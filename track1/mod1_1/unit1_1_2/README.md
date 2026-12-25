# Unit 1.1.2 — ARMv8 Reset-to-Userspace Boot Chain, Standalone U-Boot & Secure Boot (FIT)

> **Track:** Track 1 · **Module:** 1.1 (Boot Chain, Device Tree & Embedded Linux Builds)
> **Status:** Pre-generated README *(exact U-Boot/FIT lab commands will be paired with companion files when we reach this unit)*
> **Goal:** Upgrade Module 9's conceptual Secure Boot knowledge into real artifacts: compile and boot standalone **U-Boot (`qemu_arm64_defconfig`)** on QEMU, inspect live boot handoffs (`bdinfo`/`fdt`/`booti`), dissect a **FIT (Flattened Image Tree)** descriptor, and read real U-Boot signature-verification code.

---

## 1. Mental Model & Theory

From Module 9, you already know the high-level chain of trust. Here are the concrete ARMv8 mechanics behind it:

1. **Reset-to-Userspace Handoff:**
   - **Immutable Boot ROM (Mask ROM):** Hardcoded in silicon; verifies **TF-A BL2** against an OTP/eFuse public-key hash.
   - **ARM Trusted Firmware (TF-A: BL1 → BL2 → BL31 at EL3):** Initializes secure world, DDR, and **PSCI** (Power State Coordination Interface); stays resident at EL3 as the Secure Monitor; hands off to BL33 (**U-Boot** or **UEFI**) at EL2.
   - **U-Boot / UEFI (EL2 or EL1):** Initializes storage/network/console, verifies the **FIT image** (kernel + DTB + initramfs bundled together), passes the physical DTB address in register **`x0`**, and jumps to the Hypervisor (EL2) or Linux Kernel (`booti`, EL1/EL2).
2. **Why Buildroot's Default QEMU Config Skipped U-Boot:** Passing `-kernel Image` to QEMU lets QEMU's built-in miniature loader act as the bootloader. Building standalone **U-Boot `qemu_arm64_defconfig`** (~2 min!) lets you actually drive a real bootloader console.
3. **Why FIT Images Must Sign Kernel *and* DTB Together:** If the kernel is signed but the Device Tree (DTB) isn't, an attacker can edit the DTB's `bootargs` (`init=/bin/sh`) or remap memory/peripherals—breaking Secure Boot without touching a single kernel byte.

---

## 2. Lab Plan (WSL2 Ubuntu)

### Step A — Build & Boot Standalone U-Boot (~2 Min Build)
1. Clone a shallow stable U-Boot release inside `~/automotive-labs/mod1_1/u-boot`.
2. Cross-compile with your Buildroot (or `aarch64-linux-gnu-`) toolchain:
   ```bash
   make CROSS_COMPILE=aarch64-linux-gnu- qemu_arm64_defconfig
   make CROSS_COMPILE=aarch64-linux-gnu- -j$(nproc)
   ```
3. Boot QEMU with `-bios u-boot.bin` (without `-kernel`) and hit any key to drop into the `=> ` U-Boot prompt!
4. Run live bootloader inspection commands:
   - `bdinfo` (DRAM bank, relocation address, `fdt_blob` address)
   - `fdt addr $fdtcontroladdr; fdt print /` (live Device Tree inside U-Boot!)
   - Boot your Unit 1.1.1 Buildroot kernel `Image` via `virtio` / QEMU fw_cfg or TFTP/disk and `booti`, recording stage-by-stage boot timestamps (`U-Boot banner → kernel start → /sbin/init`).

### Step B — Dissect & Build a FIT Image Descriptor (`.its`)
- **Mode 1 / Mode 2 (`TODO`):** Hand-type a compact `kernel.its` descriptor bundling your ARM64 `Image` + `virt.dtb` with SHA-256 hash nodes and an RSA signature block, compile it with `mkimage -f kernel.its image.fit`, and inspect the output with `dumpimage -l image.fit`.
- **Fault Injection:** Flip 1 byte in `image.fit` (e.g., via Python or `dd`) and watch hash/signature verification reject the tampered image!

---

## 3. Standards Bridge (ISO/SAE 21434)
Map 3 concrete boot threats (STRIDE-style):
- **Unlocked U-Boot CLI** (`bootdelay > 0` in production) → attacker alters `bootargs` / dumps memory.
- **Unsigned DTB** → attacker modifies kernel command line or disables SMMU/security nodes.
- **Downgrade / Rollback attack** → attacker flashes an *old*, legitimately signed kernel with a known CVE → blocked only by monotonic **anti-rollback counters** (OTP/RPMB).

---

## 4. Structured Industry Codebase Reading Drill (Bootlin Elixir — U-Boot)
Open U-Boot source (locally in `~/automotive-labs/mod1_1/u-boot` or on `elixir.bootlin.com/u-boot/latest/source/`) and read `boot/image-fit-sig.c` (named `common/image-sig.c` in older releases), specifically `fit_image_verify_required_sigs()` and `fit_config_verify_required_sigs()`:
1. How does U-Boot locate the trusted public keys (which Device Tree holds them—the *untrusted* FIT or U-Boot's *control* FDT)?
2. In `fit_config_verify_required_sigs()`, what happens if an attacker strips the `signature` subnode out of a FIT configuration when `required = "conf"` is set?
3. In what order are the image hash and the cryptographic signature verified?

## Answers (Code Read + Check):
1. 
2. 
3. 
