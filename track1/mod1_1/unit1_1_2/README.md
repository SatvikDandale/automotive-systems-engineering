# Unit 1.1.2 — ARMv8 Boot Chain, Standalone U-Boot & Secure Boot (FIT)

> **Track:** Track 1 · **Module:** 1.1 (Boot Chain, Device Tree & Embedded Linux Builds)
> **Goal:** Upgrade Module 9's conceptual Secure Boot knowledge into real hands-on artifacts: compile and boot standalone **U-Boot (`qemu_arm64_defconfig`)** on QEMU, inspect live boot handoffs (`bdinfo`/`fdt`/`booti`), build & tamper-test a signed **FIT (Flattened Image Tree)** image, and read U-Boot's real signature-verification code.
> **Files in this directory:**
> - [README.md](./README.md) — Theory, step-by-step commands, standards bridge & code read
> - [kernel.its](./kernel.its) — Mode 2 (`TODO`) FIT image descriptor for `mkimage`

---

## 1. Mental Model & Theory

### 1.1 The ARMv8 Reset-to-Userspace Boot Chain
Every production ARM64 automotive SoC (Qualcomm SA8295P, NVIDIA Orin, Renesas R-Car) boots through a strict chain of privilege handoffs where **each stage verifies the next stage's cryptographic signature before jumping to it**:

```text
Power On
  └─► Boot ROM (Mask ROM, burned into silicon, immutable)
        │  verifies BL2 hash against eFuse/OTP root key
        ▼
      TF-A: BL1 → BL2 → BL31 (EL3 — Secure Monitor)
        │  initializes DDR RAM, secure world, PSCI power-state services
        │  BL31 stays resident at EL3 forever; drops privilege to EL2
        ▼
      U-Boot / UEFI (BL33 at EL2 or EL1)
        │  initializes console/storage, verifies FIT image (kernel + DTB)
        │  places DTB physical address in register x0, runs `booti`
        ▼
      Hypervisor (EL2) or Linux Kernel (EL1) → mounts rootfs → /sbin/init (EL0)
```

### 1.2 Why Unit 1.1.1 Skipped U-Boot (and Why We Add It Now)
In Unit 1.1.1, Buildroot's `start-qemu.sh` passed `-kernel Image` directly to QEMU. That uses QEMU's built-in shortcut loader—skipping U-Boot completely.
Here we pass **`-bios u-boot.bin`** instead so QEMU boots a **real bootloader** from reset, giving you a live `=>` prompt to inspect RAM banks, inspect the live Device Tree, set `bootargs`, and manually launch your Buildroot Linux kernel with `booti`.

### 1.3 What Is a FIT (Flattened Image Tree) Image?
Historically, embedded Linux shipped a bare kernel (`Image`) and a bare Device Tree (`.dtb`) as separate unsigned files. A **FIT image (`.fit` / `.itb`)** bundles the **kernel + DTB (+ optional initramfs)** inside a single Device-Tree-formatted container along with **SHA-256 hashes** and **RSA/ECDSA signatures**:
- **Why signing the kernel alone is broken:** If an attacker can swap or edit an unsigned `.dtb`, they can change `bootargs` to `init=/bin/sh` (instant root shell!) or disable the SMMU—completely defeating Secure Boot without changing a single byte of the kernel.
- **Where the public key lives:** The trusted public key is **never** trusted from inside the FIT image itself—it is baked into **U-Boot's own signed control DTB** (`u-boot.dtb`), which was verified by TF-A earlier in the chain.

**Cloud Anchor:** Think of a FIT image like a signed OCI container image manifest (`digest` + Cosign signature), where the container runtime's pinned trust policy is U-Boot's control FDT.

---

## 2. Lab Plan (WSL2 Ubuntu — `~/automotive-labs/mod1_1`)

### Step A — Build & Boot Standalone U-Boot (~2 Min Build)

**1. Install U-Boot build & FIT signing prerequisites:**
```bash
sudo apt install -y libssl-dev libgnutls28-dev uuid-dev pkg-config swig python3-dev python3-setuptools openssl
```

**2. Clone a stable U-Boot release into `~/automotive-labs/mod1_1/u-boot`:**
```bash
mkdir -p ~/automotive-labs/mod1_1
cd ~/automotive-labs/mod1_1
git clone --depth 1 --branch v2025.01 https://source.denx.de/u-boot/u-boot.git
cd u-boot
```
*(If `source.denx.de` is slow, use the official GitHub mirror: `git clone --depth 1 --branch v2025.01 https://github.com/u-boot/u-boot.git`.)*

**3. Cross-compile U-Boot (plus host FIT tools) for QEMU ARM64 (~1–2 min on 16 cores):**
```bash
make CROSS_COMPILE=aarch64-linux-gnu- qemu_arm64_defconfig
make CROSS_COMPILE=aarch64-linux-gnu- -j$(nproc)
ls -lh u-boot.bin tools/mkimage tools/dumpimage tools/fit_check_sign
```
*(If `tools/fit_check_sign` was not built by default, run `make tools-only`.)*

**4. Boot QEMU with U-Boot (`-bios`) + your Unit 1.1.1 Buildroot kernel & rootfs:**
We use QEMU's `-device loader` to preload Buildroot's `Image` into guest RAM at `0x40400000` (right above QEMU's auto-generated DTB at `0x40000000`) and attach Buildroot's `rootfs.ext4` as a VirtIO block disk. *(Note: always use `$HOME/...`, never `~/...`, inside `file=` arguments—Bash does not expand `~` after `file=`!)*
```bash
qemu-system-aarch64 \
  -M virt \
  -cpu cortex-a57 \
  -smp 2 \
  -m 512M \
  -nographic \
  -bios "$HOME/automotive-labs/mod1_1/u-boot/u-boot.bin" \
  -device loader,file="$HOME/automotive-labs/buildroot/output/images/Image",addr=0x40400000,force-raw=on \
  -drive file="$HOME/automotive-labs/buildroot/output/images/rootfs.ext4",if=none,format=raw,id=hd0 \
  -device virtio-blk-device,drive=hd0
```
*(Press **any key** within 2 seconds during `Hit any key to stop autoboot:` to drop into the `=> ` U-Boot prompt!)*

**5. Inspect live bootloader state & manually boot Linux from `=> `:**
```text
=> bdinfo
=> fdt addr $fdtcontroladdr
=> fdt print /chosen
=> setenv bootargs "console=ttyAMA0 root=/dev/vda rw"
=> booti 0x40400000 - $fdtcontroladdr
```
**What to observe:**
- `bdinfo` shows `DRAM bank` starting at `0x40000000` (size `0x20000000` = 512 MB), U-Boot's relocated address near top of RAM, and `fdt_blob` (`$fdtcontroladdr`).
- `booti <kernel_addr> <initrd_or_-> <dtb_addr>` hands `x0 = $fdtcontroladdr` to Linux and boots straight into your Buildroot `login:` prompt! *(U-Boot v2025.01's strict LMB may print a harmless `ERROR: reserving fdt memory region failed` notice—safe to ignore if Linux boots; `$fdt_addr` at `0x40000000` is the alternative. Exit QEMU with `Ctrl-A` then `X`.)*

---

### Step B — Build, Sign & Tamper-Test a FIT Image (Mode 2: `TODO`)

**1. Prepare a working directory with your Buildroot `Image` and a dumped `virt.dtb`:**
```bash
mkdir -p ~/automotive-labs/mod1_1/fit-lab/keys
cd ~/automotive-labs/mod1_1/fit-lab

# Dump QEMU's exact runtime DTB (without booting)
qemu-system-aarch64 -M virt,dumpdtb=virt.dtb -cpu cortex-a57 -smp 2 -m 512M

# Symlink Buildroot's kernel Image here (no copying huge binaries)
ln -sf ~/automotive-labs/buildroot/output/images/Image ./Image

# Generate an RSA-2048 signing key pair (for lab use only)
openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:2048 -out keys/dev.key
openssl req -batch -new -x509 -subj "/CN=auto-lab-dev" -key keys/dev.key -out keys/dev.crt
```

**2. Hand-type `kernel.its`** (referring to [kernel.its](./kernel.its) and filling in the 2 `TODO` blanks—the hash algorithm and which images the configuration must sign!).

**3. Compile and sign `image.fit` using U-Boot v2025.01's own `mkimage`/`dumpimage`, writing the public key into a copy of `virt.dtb` (`pubkey.dtb`):**
```bash
cp virt.dtb pubkey.dtb
UBOOT_TOOLS="$HOME/automotive-labs/mod1_1/u-boot/tools"
"$UBOOT_TOOLS/mkimage" -f kernel.its -k keys -K pubkey.dtb -r image.fit
"$UBOOT_TOOLS/dumpimage" -l image.fit
```
*(Notice `-r` marks the key as **`required = "conf"`** in `pubkey.dtb` so unsigned configurations are rejected!)*

**4. Verify the signed FIT image using `fit_check_sign`:**
*(Why verify on the host with `fit_check_sign` instead of `bootm` inside QEMU? Because `qemu_arm64_defconfig` gets its DTB dynamically from QEMU via `CONFIG_OF_BOARD` rather than an embedded `u-boot.dtb` carrying the public key, and doesn't enable `CONFIG_FIT_SIGNATURE` by default. `fit_check_sign` runs U-Boot's **exact same** `boot/image-fit-sig.c` verification code!)*
```bash
"$UBOOT_TOOLS/fit_check_sign" -f image.fit -k pubkey.dtb
```
**Observe:** `Signature check OK`!

**5. Fault Injection — Tamper 1 Byte & Watch Verification Fail:**
```bash
cp image.fit image_tampered.fit
# Flip 1 byte inside the payload (offset 4096)
python3 -c '
data = bytearray(open("image_tampered.fit", "rb").read())
data[4096] ^= 0xFF
open("image_tampered.fit", "wb").write(data)
'
"$UBOOT_TOOLS/fit_check_sign" -f image_tampered.fit -k pubkey.dtb
```
**Observe:** Verification **fails** immediately (bad hash / bad signature)!

---

## 3. Standards Bridge (ISO/SAE 21434 — Secure Boot Threat Model)
Keep these 3 production automotive boot threats sharp:
1. **Unlocked U-Boot CLI (`bootdelay > 0` in production):** An attacker on the UART serial pins interrupts autoboot, sets `bootargs="init=/bin/sh"`, or dumps secrets from RAM. Production images compile out interactive shells or require signed boot scripts.
2. **Unsigned DTB:** Even with a signed kernel, an unsigned DTB lets an attacker alter `chosen/bootargs` or disable SMMU/security nodes—which is why FIT signs the entire **configuration** (`kernel` + `fdt` together).
3. **Rollback / Downgrade Attack:** An attacker flashes an *older*, validly signed firmware that has a known CVE. Signatures alone cannot stop this—silicon needs monotonic **anti-rollback counters** (eFuses/OTP or eMMC RPMB).

---

## 4. Structured Industry Codebase Reading Drill (U-Boot)
Open `~/automotive-labs/mod1_1/u-boot/boot/image-fit-sig.c` (or on Bootlin Elixir: `https://elixir.bootlin.com/u-boot/latest/source/boot/image-fit-sig.c`) and inspect `fit_image_verify_required_sigs()` (line 186) and `fit_config_verify_required_keys()` (line 469):
1. Where does U-Boot look for the trusted public keys (inside the *untrusted* FIT image, or inside U-Boot's *control* FDT)?
2. In `fit_config_verify_required_keys()`, what happens if an attacker strips the `signature` node out of a FIT configuration when `required = "conf"` is set?
3. Why does signing the **configuration** (which signs the hashes of both `kernel-1` and `fdt-1`) close the "mix-and-match" attack where an attacker pairs a validly signed kernel from Release 1 with a validly signed DTB from Release 2?

## Answers (Code Read + Check):
1. 
2. 
3. 
