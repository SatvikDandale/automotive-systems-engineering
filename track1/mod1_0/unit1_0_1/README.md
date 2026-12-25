# Unit 1.0.1 — Modern C++17 Everyday Systems Idioms, CMake & Strict Compiler Discipline

> **Track:** Track 1 · **Module:** 1.0 (Foundations Bridge)
> **Goal:** Upgrade from plain C to strict, deterministic everyday C++17 with CMake, Ninja, `-Werror`, ASan, and UBSan.
> **Files in this directory:**
> - [env_check.sh](./env_check.sh) — 1-shot WSL2 hardware/toolchain check
> - [CMakeLists.txt](./CMakeLists.txt) — Reusable strict C++17 + sanitizer build config
> - [main.cpp](./main.cpp) — Minimal RAII + frame-parser lab with 3 fault-injection toggles

---

## 1. Mental Model & Theory

Coming from cloud/distributed systems, runtimes (GC, borrow checker, container restarts) absorb many memory bugs and resource leaks. In automotive C++17, **the compiler, deterministic destructors, and sanitizers are your guardrails**.

**Cloud Anchor:** Think of RAII (`ScopedFd`, `std::unique_ptr`) like Go's `defer` or Python's `with`—except ownership and cleanup are baked into the **type itself**, run deterministically on every exit path, and introduce zero GC pauses.

Skip obscure template metaprogramming. Focus on the **8 everyday C++17 idioms** you see constantly in real automotive codebases:

| Idiom | Why It Matters in Automotive C++17 |
|---|---|
| `<cstdint>` (`uint8_t`, `uint16_t`, `int32_t`) | Exact bit widths for wire formats and hardware registers (never rely on `int`/`long` size). |
| `enum class Foo : uint8_t` | Strongly typed, scoped, fixed width—won't silently convert to `int` or pollute global scope. |
| `constexpr` | Typed compile-time constants replacing unsafe C `#define` macros. |
| `std::array<T, N>` | Fixed-size stack buffer with zero heap allocation (unlike `std::vector`). |
| RAII + Move (`= delete` copy) | Exactly one owner per OS resource (FD, mutex, DMA buffer). Moving transfers ownership and clears source (`-1`). |
| `std::unique_ptr<T>` | Single-owner heap smart pointer with zero ref-count overhead (unlike `std::shared_ptr`). |
| `noexcept` & `[[nodiscard]]` | `noexcept` forbids exceptions in destructors/moves/hot paths; `[[nodiscard]]` flags ignored error returns. |
| `extern "C"` *(preview for 1.0.2)* | Prevents C++ name mangling when linking C libraries (Linux UAPI, QNX, vendor SDKs). |

---

## 2. Runnable Lab (WSL2 Ubuntu)

> **Golden Rule:** Keep all Linux builds inside WSL2's native ext4 (`~/automotive-labs`), never `/mnt/c/...`.

### Step A — Environment Discovery (One Time)
Copy this unit folder into WSL2 ext4 and run `env_check.sh`:
```bash
mkdir -p ~/automotive-labs/mod1_0
cp -r "/mnt/c/Users/satvi/OneDrive/Desktop/C++/automotive/track1/mod1_0/unit1_0_1" ~/automotive-labs/mod1_0/
cd ~/automotive-labs/mod1_0/unit1_0_1
chmod +x env_check.sh
./env_check.sh
```
*(If `env_check.sh` complains about `\r` line endings from Windows, run `sed -i 's/\r$//' env_check.sh` first.)*

If `g++`, `cmake`, or `ninja` are `MISSING`, install only what Unit 1.0.1 needs:
```bash
sudo apt update && sudo apt install -y build-essential cmake ninja-build
```

### Step B — Build & Run Clean Baseline
```bash
cmake -S . -B build -G Ninja
cmake --build build
./build/unit1_0_1
```
**What to observe (normal behavior):**
- `fd1` becomes `-1` after `ScopedFd fd2 = std::move(fd1);`.
- `[ScopedFd] closed fd=...` prints **once** when `main()` exits—not twice.
- `parsed id=1 raw_value=600 status=0` decodes the big-endian bytes `{0x02, 0x58}`.
- Zero warnings under `-Wall -Wextra -Wconversion -Wsign-conversion -Wshadow -Werror`.

### Step C — Fault Injections (One at a Time)
Open `main.cpp`, scroll to `FAULT INJECTION ZONE`, uncomment **one** bug at a time, rebuild (`cmake --build build`), and run `./build/unit1_0_1`. Revert each bug before trying the next.

1. **Bug 1 — Implicit narrowing conversion:** Should fail at **compile time** (`-Wconversion -Werror`).
2. **Bug 2 — Signed integer overflow:** Compiles cleanly, crashes at **runtime** with **UBSan**.
3. **Bug 3 — Use-after-free:** Compiles cleanly, crashes at **runtime** with **ASan** (`heap-use-after-free`).

Record what each tool printed (or any surprises).

---

## 3. Standards & Deep Dive Bridge

**Why MISRA C++:2023 targets C++17 (ISO/IEC 14882:2017):**
In C and C++, signed integer overflow and use-after-free are **Undefined Behavior (UB)**—not predictable wrap-around or clean panics. An optimizing compiler is legally allowed to delete bounds checks assuming UB never occurs.

- **Compiler warnings (`-Werror -Wconversion -Wsign-conversion -Wshadow`)** catch value-loss and shadowing bugs before a binary exists.
- **Sanitizers (ASan/UBSan)** catch runtime UB in unit tests/CI. *(Never leave sanitizers enabled in production RT loops or latency benchmarks—they alter memory layout and timing.)*
- **MISRA C++:2023** codifies coding discipline (explicit conversions, single-owner RAII, bounded lifetimes, no UB) so those bugs aren't written in the first place.

---

## 4. Check Questions (Before Moving to Unit 1.0.2)

Answer these in your own words without googling:
1. In `ScopedFd`, **why did we `= delete` the copy constructor and copy assignment operator** instead of keeping the compiler-generated ones? What concrete failure happens if you delete those two lines?
2. In Bug 2 (`INT32_MAX + argc`), **why did we add `argc` instead of `1`**, and why is *signed* integer overflow worse in C++ than *unsigned* wrap-around?
3. *(Bonus)* In `parse_frame`, why did we write `static_cast<uint32_t>(bytes[1]) << 8U` before casting back to `uint16_t`?

---

## 5. Notes / Observations
*(Jot down your env output, surprises, or mistakes here for future reference.)*
- Without == delete in the copy constructor the program worked. But it is necessary because of this:
-- Without it, the C++ generates shallow member-wise copy so 2 objects end up using "same integer" object.
-- Then if one member closes the file descriptor, the other member is also affected.

- Bug 2: If we use static hardcoded INT32_MAX + 1, compiler knows it is going to overflow and will flag - it will not be a runtime error anymore. 
- unsigned int overflow is expected to wrap around and start at 0. signed int overflow is undefined behaviour.

- For static_cast, need to learn more eventually.
