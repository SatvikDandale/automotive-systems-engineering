# Unit 1.0.2 — ELF Binaries, Linking, Syscalls (`strace`) & Native `gdb` Fluency

> **Track:** Track 1 · **Module:** 1.0 (Foundations Bridge)
> **Goal:** Build fluency with ELF sections, C++ name mangling, `extern "C"`, the syscall boundary (`strace`), and native `gdb` crash debugging *before* touching cross-compilers, Buildroot, or remote QEMU debugging.
> **Files in this directory:**
> - [CMakeLists.txt](./CMakeLists.txt) — Strict C++17 build with `-g -O0` (no sanitizers, clean ELF & gdb symbols)
> - [main.cpp](./main.cpp) — Minimal globals (`.rodata`/`.data`/`.bss`), C++ overloads, `extern "C"`, and crash toggle

---

## 1. Mental Model & Theory

Before a binary runs on an ECU, your source goes through **4 stages**: Preprocessing → Compiling → Assembling → Linking. The output on Linux/QNX is an **ELF (Executable and Linkable Format)** file organized into sections:

| Section | What Lives Here | Lives on Disk? |
|---|---|---|
| `.text` | Machine code instructions | Yes (read-only/exec) |
| `.rodata` | String literals & read-only constants | Yes (read-only) |
| `.data` | Initialized globals (`g_init_val = 42`) | Yes (read/write) |
| `.bss` | Zero-initialized globals (`g_zero_val = 0`) | **No** (just a size; kernel zeroes RAM at load!) |

**Cloud Anchor:** In managed languages, reflection/stack traces hide the binary layout and OS boundary. In embedded systems, **you** are expected to know why `.bss` doesn't bloat flash size, why `extern "C"` prevents linker errors, and how to read a raw crash backtrace.

---

## 2. Runnable Lab (WSL2 Ubuntu)

### Step A — Create Directory, Hand-Type & Build
Create the folder in WSL2 ext4, **hand-type** `CMakeLists.txt` and `main.cpp` by reading the reference files in this directory (don't `cp -r`—hand-typing builds C++ muscle memory!), then build and run:
```bash
mkdir -p ~/automotive-labs/mod1_0/unit1_0_2
cd ~/automotive-labs/mod1_0/unit1_0_2
# Hand-type CMakeLists.txt and main.cpp here (refer to the files in this folder)
cmake -S . -B build -G Ninja
cmake --build build
./build/unit1_0_2
```

### Step B — Inspect the ELF Binary (`readelf`, `size`, `nm`, `objdump`, `ldd`)
Run these one by one and notice what each reveals:
```bash
# 1. Architecture & entry point
readelf -h build/unit1_0_2 | grep -E "Class|Machine|Entry point"

# 2. Section sizes (.text, .data, .bss)
size build/unit1_0_2

# 3. Raw mangled symbols vs. demangled C++ symbols (-C)
nm build/unit1_0_2 | grep -E "g_init_val|g_zero_val|scale_reading|c_abi_add"
nm -C build/unit1_0_2 | grep -E "scale_reading|c_abi_add"

# 4. Shared libraries needed at runtime
ldd build/unit1_0_2

# 5. Disassemble just c_abi_add (short & readable!)
objdump -d --disassemble=c_abi_add build/unit1_0_2
```
**What to observe:**
- `scale_reading` has mangled names like `_Z13scale_readingi` and `_Z13scale_readingii`, while `c_abi_add` is simply `c_abi_add`!
- Notice `g_init_val` has symbol type **`D`** (`.data`), while `g_zero_val` has **`B`** (`.bss`).

### Step C — Trace the Syscall Boundary (`strace`)
```bash
strace -e trace=getpid,write ./build/unit1_0_2
```
Every call you see crossed from **userspace (ring 3 / EL0)** into the **Linux kernel (ring 0 / EL1)** and back.

### Step D — Crash Diagnosis in Native `gdb`
1. Uncomment the two `CRASH INJECTION` lines in `main.cpp`.
2. Rebuild: `cmake --build build`
3. Confirm it crashes: `./build/unit1_0_2` (expect `Segmentation fault`).
4. Diagnose in `gdb`:
```bash
gdb ./build/unit1_0_2
```
Inside the `(gdb)` prompt, run:
```text
run
bt
info locals
print ptr
list
quit
```
Look at how `bt` (backtrace) immediately points you to the exact function, file, and line number where `ptr = 0x0` was dereferenced.

---

## 3. Why This Matters Ahead
Every later Track 1 skill uses these exact tools:
- **Module 1.1:** Cross-compiling (`aarch64-linux-gnu-readelf`), sysroots, and remote `gdbserver` / `-s -S`.
- **Module 1.2:** Decoding a real Linux kernel oops stack trace back to a line number with `addr2line`.

---

## 4. Practice Exercises (Modes 2 & 3)

### Mode 2 — Fill-in-the-Blanks (`TODO`)
Add this small snippet to `main.cpp` (replacing each `/* TODO ... */`) and verify it compiles with `-Werror` and runs cleanly:
```cpp
// Goal: a safe pointer helper that refuses nullptr without crashing
int32_t safe_double(/* TODO: const pointer to int32_t named ptr */) {
    if (/* TODO: check for null pointer */) {
        return 0;
    }
    return /* TODO: dereference ptr and multiply by 2 */;
}
```
Call `safe_double(&reading)` and `safe_double(nullptr)` in `main()`, rebuild, and check `nm -C build/unit1_0_2 | grep safe_double`.

### Mode 3 — From Scratch (No Solution Shown Upfront)
Write a **new** ~10-line addition in `main.cpp` completely from scratch:
- Add a zero-initialized global `int32_t g_counter` and an `extern "C"` function `int32_t bump_counter(int32_t step)` that adds `step` to `g_counter` and returns the new value.
- Call it from `main()`, rebuild, and verify with `nm` that `g_counter` is in `.bss` (`B`) and `bump_counter` is **not** name-mangled.

---

## 5. Check Questions (Before Moving to Unit 1.0.3)
1. Why doesn't a large zero-initialized global array (`int32_t buf[100000] = {};`) make your ELF binary on flash 400 KB larger?
2. Why does C++ need **name mangling**, and why do C headers used by C++ wrap declarations in `extern "C"`?
3. When your program crashed inside `gdb`, what exact command showed *who* called `process_sensor` with `bad_ptr`?


## Answers:
1. Googled it - why waste space setting up 0es in flash/ELF file - linkers know the start location and size of zeros and the sapce is reserved and zeroed in RAM only at boot time
2. Googled it - name mangling is used to encode type and scope details into the symbol names of machine code so linker can tell overloaded functions apart as an example.
3. bt command showed backtrace showing exact function which crashed.