# Unit 1.1.4 — Yocto LTS (`5.0 Scarthgap`) — Scoped 16 GB-Safe Workflow

> **Track:** Track 1 · **Module:** 1.1 (Boot Chain, Device Tree & Embedded Linux Builds)
> **Goal:** Understand why production automotive BSPs use **Yocto LTS** over Buildroot, author **one custom `.bb` recipe** for your Unit 1.1.3 `mockd` daemon, deliberately trigger & diagnose a BitBake QA failure from `log.do_*`, and practice `devtool`—strictly guardrailed for a **16 GB RAM** Windows 11 + WSL2 laptop.
> **Files in this directory:**
> - [README.md](./README.md) — Theory, 16 GB guardrails, step-by-step commands & code read
> - [local_guardrails.conf](./local_guardrails.conf) — Copy-reference `conf/local.conf` block (sstate CDN + `rm_work` + RAM caps)
> - [mockd_1.0.bb](./mockd_1.0.bb) — Mode 2 (`TODO`) BitBake CMake recipe for `mockd`

---

## 1. Mental Model & Theory

### 1.1 Buildroot vs. Yocto — Why Production Automotive Picks Yocto
| Dimension | Buildroot (Units 1.1.1–1.1.3) | Yocto Project / OpenEmbedded (Unit 1.1.4) |
|---|---|---|
| **What it builds** | A fast, minimal rootfs + kernel via `make` | A full, reproducible, custom Linux **distribution** |
| **Modularity** | Monolithic tree (`make menuconfig`) | Composable **layers** (`meta-arm`, `meta-rauc`, `meta-iceoryx2`, OEM BSPs) |
| **Automotive compliance** | Manual license/CVE tracking | Built-in per-package **SPDX SBOMs**, CVE checks, reproducible cross-SDKs |
| **Build speed / weight** | ~20 min, ~5 GB disk | Heavy without mirrors; fast with **sstate CDN mirrors** |

**Cloud Anchor:** If Buildroot is a handcrafted `Makefile`, Yocto is **Bazel + Nix + Debian packaging** combined: every recipe computes a content hash of its inputs, downloads prebuilt outputs from a shared cache (**sstate**) if someone already built that exact hash, and outputs installable `.rpm`/`.ipk` packages.

### 1.2 Version Hygiene
**Never use Yocto Kirkstone 4.0** (EOL April 2026). We use **Yocto 5.0 Scarthgap LTS** (supported to April 2028, fully compatible with our WSL2 Ubuntu 22.04 host's Python 3.10 & GCC 11.4). *(Yocto 6.0 Wrynose LTS is supported to April 2030 and replaces monolithic `poky` with `bitbake-setup`.)*

### 1.3 BitBake Anatomy (The 4 Concepts You Need)
1. **Layers (`meta-*` listed in `conf/bblayers.conf`):** Stacked folders of recipes. You never hack upstream `poky` directly—you put your changes in your own layer (`meta-auto-lab`).
2. **`conf/local.conf`:** Machine target (`MACHINE = "qemuarm64"`), thread caps, and sstate cache settings.
3. **Recipe (`.bb`) & Override (`.bbappend`):**
   - A `.bb` file tells BitBake how to build one piece of software: `SRC_URI` (where code lives), `DEPENDS` (**build-time** libraries/tools), `RDEPENDS:${PN}` (**runtime** packages needed on target), and `inherit cmake` (reusable build class).
   - A `.bbappend` in your layer tweaks an upstream recipe (e.g., adding a patch or config flag) without forking it.
4. **The Task Graph (what `bitbake <recipe>` actually runs):**
   ```text
   do_fetch → do_unpack → do_patch → do_configure → do_compile → do_install → do_package
   ```
   When a build fails, BitBake prints the exact path to `tmp/work/.../temp/log.do_<task>`—**that log file is always your first stop!**

---

## 2. 16 GB RAM Guardrails (Read Before Running BitBake!)

Your WSL2 ext4 has **930+ GB free**, and **7.4 GiB default RAM** inside WSL2 on a 16 GB Windows 11 host. Remember how multiple Remote-WSL editors caused OOM earlier! Follow these **4 strict guardrails**:
1. Run BitBake from a **plain Ubuntu WSL2 terminal** (do NOT open `~/automotive-labs/mod1_1/yocto` in VS Code Remote-WSL!).
2. Keep `%UserProfile%\.wslconfig` conservative if you tune it (e.g., `memory=8GB`, `swap=8GB`—leaving ~8 GB for Windows 11).
3. Apply [local_guardrails.conf](./local_guardrails.conf) in `conf/local.conf`:
   - **Official JSDelivr `SSTATE_MIRRORS` + `BB_HASHSERVE_UPSTREAM = "wss://hashserv.yoctoproject.org/ws"`** (with `python3-websockets` installed!) so BitBake downloads prebuilt GCC/glibc/CMake instead of compiling them cold.
   - **`INHERIT += "rm_work"`** so BitBake deletes huge intermediate build trees after each recipe finishes.
   - **`BB_NUMBER_THREADS = "4"`** and **`PARALLEL_MAKE = "-j 4"`** so parallel C++ linkers never OOM 8 GB RAM.
4. **Scope discipline:** We build **`bitbake mockd`** (one single recipe—seconds to a few minutes with sstate!)—we do **NOT** need a full `systemd` desktop image build! *(Optional: only run `bitbake core-image-minimal` with SysVinit if sstate cache hits are fast and you want to boot it via `runqemu qemuarm64 nographic`.)*

---

## 3. Lab Plan (WSL2 Ubuntu — `~/automotive-labs/mod1_1/yocto`)

### Step A — Install Yocto Host Prerequisites & Clone Scarthgap LTS

**1. Install required Ubuntu 22.04 Yocto host packages:**
```bash
sudo apt update && sudo apt install -y \
  gawk wget git diffstat unzip texinfo gcc build-essential chrpath socat \
  cpio python3 python3-pip python3-pexpect xz-utils debianutils iputils-ping \
  python3-git python3-jinja2 python3-subunit zstd liblz4-tool file locales
sudo locale-gen en_US.UTF-8
```
*(Ubuntu 22.04's `apt` ships `python3-websockets` **9.1**, which is too old for BitBake Scarthgap's `open_timeout=` kwarg in `bitbake/lib/bb/asyncrpc/client.py:93`. Install `websockets>=10.0` via `pip` instead:)*
```bash
python3 -m pip install --user "websockets>=10.0,<14"
```
*(If a stale `python3-websockets` is already installed and `bitbake-layers` still picks it up, remove it with `sudo apt remove -y python3-websockets`.)*

**2. Clone `poky` (`scarthgap` branch) on native ext4:**
```bash
mkdir -p ~/automotive-labs/mod1_1/yocto
cd ~/automotive-labs/mod1_1/yocto
git clone --depth 1 -b scarthgap https://git.yoctoproject.org/poky
```

**3. Reset WSL2 `$PATH` (no Windows spaces!), initialize the build environment & append our 16 GB guardrails:**
```bash
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
cd ~/automotive-labs/mod1_1/yocto/poky
source oe-init-build-env ../build-arm64
```
*(Your shell is now inside `~/automotive-labs/mod1_1/yocto/build-arm64` with `bitbake` and `devtool` on `$PATH`.)*

Append the lines from [local_guardrails.conf](./local_guardrails.conf) to the bottom of `conf/local.conf`.

**4. Create and register your own custom layer (`meta-auto-lab`):**
```bash
bitbake-layers create-layer ../meta-auto-lab
bitbake-layers add-layer ../meta-auto-lab
bitbake-layers show-layers
```
Confirm `meta-auto-lab` appears in the layer list!

---

### Step B — Author Your First Custom `.bb` Recipe (Mode 2: `TODO`)

**1. Create the recipe folder and copy your Unit 1.1.3 `mockd` source files into `files/mockd/`:**
*(Putting sources inside a subdirectory `files/mockd/` avoids the deprecated `S = "${WORKDIR}"` pattern and makes `devtool modify mockd` unpack cleanly!)*
```bash
mkdir -p ../meta-auto-lab/recipes-auto/mockd/files/mockd
cp ~/automotive-labs/mod1_1/unit1_1_3/mockd/CMakeLists.txt ../meta-auto-lab/recipes-auto/mockd/files/mockd/
cp ~/automotive-labs/mod1_1/unit1_1_3/mockd/mockd.cpp ../meta-auto-lab/recipes-auto/mockd/files/mockd/
```

**2. Hand-type `../meta-auto-lab/recipes-auto/mockd/mockd_1.0.bb`** referring to [mockd_1.0.bb](./mockd_1.0.bb) and filling in the 2 `TODO` blanks (`SRC_URI` and `inherit`).

**3. Build ONLY your recipe (watch sstate fetch prebuilt toolchain/sysroot cleanly!):**
```bash
bitbake mockd
```
Verify the packaged ARM64 binary exists inside BitBake's output image directory:
```bash
find tmp/work -path "*/mockd/1.0*/image/usr/bin/mockd" -exec file {} \;
```
**Observe:** `ELF 64-bit LSB executable, ARM aarch64`!

---

### Step C — Deliberate Fault Injection, Log Triage & `devtool`

**1. Trigger the classic Yocto `installed-vs-shipped` QA error:**
Temporarily add a `do_install:append()` block at the bottom of `mockd_1.0.bb` that installs an extra file into `/opt/untracked.txt` (a path NOT covered by default `FILES:${PN}`):
```bitbake
do_install:append() {
    install -d ${D}/opt
    echo "hello" > ${D}/opt/untracked.txt
}
```
Run `bitbake mockd` and watch BitBake fail with **`QA Issue: mockd: Files/directories were installed but not shipped in any package: /opt/untracked.txt [installed-vs-shipped]`**!
Inspect the exact task log:
```bash
ls -lt tmp/work/*/mockd/1.0*/temp/log.do_*
```
Now **fix** it cleanly (either add `FILES:${PN} += "/opt/untracked.txt"` or remove the temporary `do_install:append`) and confirm `bitbake mockd` passes!

**2. Fast iterative editing with `devtool`:**
```bash
devtool modify mockd
# Check where devtool unpacked the editable workspace:
ls workspace/sources/mockd/
# Make a tiny print tweak in workspace/sources/mockd/mockd.cpp, then rebuild in ~2 seconds:
devtool build mockd
# Clean up the devtool workspace when done:
devtool reset mockd
```

---

## 4. Structured Industry Codebase Reading Drill
Inspect one real CMake recipe inside `~/automotive-labs/mod1_1/yocto/poky/meta/recipes-devtools/` (e.g., `find ../poky/meta -name "*.bb" -exec grep -l "inherit cmake" {} + | head -n 5`) and one ARM64 board `.dts` inside your Unit 1.1.1 Buildroot kernel (`arch/arm64/boot/dts/`):
1. What is the difference between `DEPENDS` and `RDEPENDS:${PN}` in a BitBake recipe?
2. How does a `.bbappend` modify an upstream recipe without forking it?
3. What BitBake task produces the final `.rpm`/`.ipk` package shipped into rootfs (and where do task logs live when a recipe fails)?

---

## 5. Module 1.1 Gate Preview (Challenge Before Module 1.2)
1. Whiteboard ARMv8 Secure Boot (EL3 → EL2 → EL1), FIT signing, and anti-rollback.
2. Explain `-s -S` vs. `gdbserver` and the QEMU `-dtb` override footgun.
3. Diagnose a broken BitBake recipe log or missing `/proc/device-tree` node.

## Answers (Code Read + Check):
1. 
2. 
3. 
