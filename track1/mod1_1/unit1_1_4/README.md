# Unit 1.1.4 — Yocto LTS (`5.0 Scarthgap` / `6.0 Wrynose`) — Scoped 16 GB-Safe Workflow

> **Track:** Track 1 · **Module:** 1.1 (Boot Chain, Device Tree & Embedded Linux Builds)
> **Status:** Pre-generated README *(exact Yocto branch & CDN sstate mirror URLs verified live when we reach this unit)*
> **Goal:** Understand why production automotive BSPs use **Yocto LTS** over Buildroot, author **one custom `.bb` recipe** for your C++17 daemon, deliberately break and debug it via BitBake logs, and practice `devtool`—strictly guardrailed for a **16 GB RAM** Windows 11 + WSL2 laptop.

---

## 1. Mental Model & Theory

1. **Buildroot vs. Yocto:**
   - **Buildroot:** Fast, monolithic `make` build—great for prototypes, small appliances, and learning.
   - **Yocto Project (OpenEmbedded + BitBake):** Generates a full custom Linux *distribution* from composable **layers** (`meta-arm`, `meta-rauc`, `meta-iceoryx2`, OEM BSP layers). Tracks per-package licenses, SBOMs, CVEs, and produces reproducible cross-SDKs.
2. **Version Hygiene:** **NEVER use Yocto Kirkstone 4.0** (reached EOL April 2026). Target **Yocto 5.0 Scarthgap LTS** (supported to April 2028) or **Yocto 6.0 Wrynose LTS** (supported to April 2030).
3. **BitBake Anatomy:**
   - `bblayers.conf`: which layers are active.
   - `local.conf`: `MACHINE = "qemuarm64"`, parallelism caps, sstate mirror settings.
   - Recipe (`.bb`) & override (`.bbappend`): declares `SRC_URI`, `DEPENDS` (build-time), `RDEPENDS` (runtime), and runs tasks: `do_fetch` → `do_unpack` → `do_patch` → `do_configure` → `do_compile` → `do_install` → `do_package`.

---

## 2. 16 GB RAM Guardrails (Read Before Running BitBake!)

Your WSL2 ext4 has **947 GB free** (great!), and **7.4 GiB default RAM** inside WSL2 on a 16 GB Windows 11 host. To prevent OOM kills or Windows thrashing:
1. Check/tune `%UserProfile%\.wslconfig` conservatively (e.g., `memory=8GB` or `9GB`, `swap=8GB`—leaving ~7–8 GB for Windows 11).
2. In `conf/local.conf`, **always** enable:
   - `SSTATE_MIRRORS` + `BB_HASHSERVE_UPSTREAM` (pulls prebuilt shared-state artifacts from Yocto's official CDN instead of compiling GCC/glibc cold!)
   - `INHERIT += "rm_work"` (deletes intermediate build directories after each package completes)
   - `BB_NUMBER_THREADS = "4"` and `PARALLEL_MAKE = "-j 4"` (prevents 16 parallel C++ linkers from OOMing 8–9 GB RAM!)
   - Target `core-image-minimal` with **SysVinit** (do **not** pull in `systemd` on a 16 GB local build).
3. **Clean Fallback (Path B):** If CDN sstate is slow or RAM still feels tight, run local BitBake recipe parse + `devtool` + `bitbake mockd` (single recipe only!) and inspect prebuilt **SOAFEE Integration Lab QEMU ARMv8** artifacts to study a production automotive image layout.

---

## 3. Lab Plan (WSL2 Ubuntu)

### Step A — Minimal Yocto LTS Workspace & Custom Layer
1. Initialize a **Yocto 5.0 Scarthgap LTS** workspace (`git clone -b scarthgap https://git.yoctoproject.org/poky`) **or** **Yocto 6.0 Wrynose LTS** via `bitbake-setup init` (`poky-wrynose`, since monolithic `poky` was deprecated in 6.0) inside `~/automotive-labs/mod1_1/yocto`.
2. Initialize build env (`source oe-init-build-env build-arm64`), apply the 16 GB `local.conf` guardrails above, and set `MACHINE = "qemuarm64"`.
3. Create a tiny custom layer: `bitbake-layers create-layer ../meta-auto-lab` and add it via `bitbake-layers add-layer`.

### Step B — Author One Custom `.bb` Recipe (Mode 2: `TODO`)
- Write `meta-auto-lab/recipes-auto/mockd/mockd_1.0.bb` using `inherit cmake` to compile your Unit 1.1.3 C++17 daemon into `/usr/bin/mockd`.
- Build just your recipe first: `bitbake mockd` (seconds, not hours!).

### Step C — Deliberate Fault Injection & BitBake Log Triage
1. Intentionally break `do_install` (e.g., install into a path not listed in `FILES:${PN}` to trigger a classic `installed-vs-shipped` QA error) or omit a CMake dependency.
2. Run `bitbake mockd`, locate the exact failure log under `tmp/work/.../mockd/1.0/temp/log.do_*`, diagnose it, and fix the recipe.
3. Practice `devtool modify mockd` → edit source → `devtool build mockd` (how automotive engineers iterate fast in Yocto without re-running full builds).

---

## 4. Structured Industry Codebase Reading Drill
Inspect one real CMake-based `.bb` recipe in `meta-openembedded` (e.g., `meta-oe/recipes-devtools/` or `meta-networking/`) and one ARM64 board `.dts` in Linux (`arch/arm64/boot/dts/`):
1. What is the difference between `DEPENDS` and `RDEPENDS:${PN}` in the recipe you read?
2. How does a `.bbappend` modify an upstream recipe without forking it?
3. What task produces the final `.ipk`/`.rpm` package shipped into rootfs?

---

## 5. Module 1.1 Gate Preview (Challenge Before Module 1.2)
1. Whiteboard ARMv8 Secure Boot (EL3 → EL2 → EL1), FIT signing, and anti-rollback.
2. Explain `-s -S` vs. `gdbserver` and the QEMU `-dtb` override footgun.
3. Diagnose a broken BitBake recipe log or missing `/proc/device-tree` node.

## Answers (Code Read + Check):
1. 
2. 
3. 
