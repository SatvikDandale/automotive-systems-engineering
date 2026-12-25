# Unit 1.0.3 — Deterministic Memory, Struct Layout, `mlockall` & `gtest`

> **Track:** Track 1 · **Module:** 1.0 (Foundations Bridge)
> **Goal:** Feel how struct padding, lazy demand-paging (minor & major page faults), and `mlockall()` work in real Linux memory—then build a zero-allocation `FixedPool` verified by `gtest`.
> **Files in this directory:**
> - [CMakeLists.txt](./CMakeLists.txt) — Strict C++17 build (plus optional `-DBUILD_TESTS=ON` for `gtest`)
> - [main.cpp](./main.cpp) — Mode 1 (Guided Hand-Type): struct layout, minor/major page faults, `mlockall`
> - [test_pool.cpp](./test_pool.cpp) — Mode 2 (Fill-in-the-Blanks): `FixedPool<T, N>` verified against `operator new`

---

## 1. Mental Model & Theory

1. **Struct Alignment & Padding:** CPUs prefer reading an 8-byte `uint64_t` at an address divisible by 8. The compiler inserts invisible padding bytes inside structs to satisfy that alignment—ordering fields from largest to smallest shrinks memory footprint (and improves cache efficiency).
2. **Demand Paging (Minor vs. Major Page Faults):**
   - `malloc`/`new` mostly reserves *virtual* address space. Physical RAM pages aren't attached until your code first **touches** them (causing a **minor page fault**—kernel maps a zeroed RAM page, µs-scale stall).
   - If the page has to be read back from disk (swap or file-backed `mmap`), it triggers a **major page fault** (ms-scale stall!).
3. **`mlockall(MCL_CURRENT | MCL_FUTURE)`:** Pins all current and future process pages in RAM so the kernel cannot page them out, eliminating page faults inside a real-time loop (requires `sudo` / `CAP_IPC_LOCK`).

**Cloud Anchor:** In Java/Go, GC pauses and lazy paging are acceptable noise in p95 web APIs. In a 10 ms braking or ADAS loop, a single surprise major page fault can blow your deadline.

---

## 2. Runnable Lab — Mode 1: Guided Hand-Type (WSL2 Ubuntu)

Create the folder and **hand-type** `CMakeLists.txt` and `main.cpp` (referring to the files here—no `cp -r`!):
```bash
mkdir -p ~/automotive-labs/mod1_0/unit1_0_3
cd ~/automotive-labs/mod1_0/unit1_0_3
# Hand-type CMakeLists.txt and main.cpp here
cmake -S . -B build -G Ninja
cmake --build build
```

Run **twice** and compare:
```bash
# Run 1: Normal (unlocked) + major page fault probe
./build/unit1_0_3

# Run 2: With mlockall() enabled (needs sudo for CAP_IPC_LOCK)
sudo ./build/unit1_0_3 --lock
```

**What to observe:**
- `sizeof(BadLayout)` is **24 bytes**, while `sizeof(GoodLayout)` is **16 bytes** (same 3 fields, 33% smaller just by reordering!).
- Without `--lock`, Pass 1 triggers **~4,096 minor page faults** (16 MB ÷ 4 KB/page) because anonymous `mmap()` is lazy; Pass 2 drops to `0`. *(Note: an earlier draft used `std::vector<uint8_t>(16 MB)`, which eagerly zero-fills inside its constructor and hid the faults before Pass 1 even began!)*
- With `--lock` (`mlockall`), the kernel eagerly faults & pins pages inside `mmap()` itself, so **Pass 1 drops to `0`**!
- In `[Major Fault Probe]`, unmapping before `POSIX_FADV_DONTNEED` lets Linux drop the clean page-cache pages, so re-reading triggers `majflt` (and/or `minflt` + higher latency depending on host Windows disk caching).

---

## 3. Practice Exercises (Modes 2 & 3)

### Mode 2 — Fill-in-the-Blanks (`gtest` + `FixedPool`)
First install `libgtest-dev` once (if not installed):
```bash
sudo apt install -y libgtest-dev
```
Hand-type `test_pool.cpp` and fill in the 3 `/* TODO ... */` blanks. Then rebuild with tests enabled and run:
```bash
cmake -S . -B build -G Ninja -DBUILD_TESTS=ON
cmake --build build
./build/test_pool
```
You should see `[  PASSED  ] 1 test.`—proving your pool never called `operator new`.

### Mode 3 — From Scratch (No Solution Shown Upfront)
Add a second `TEST(FixedPoolTest, ...)` in `test_pool.cpp` that:
1. Acquires all slots of a `FixedPool<uint64_t, 4>`, writes distinct values into each slot, and checks each value with `EXPECT_EQ`.
2. Releases slot 2, acquires again, and verifies it returns the **same pointer** as the released slot (reusing memory deterministically).

---

## 4. Check Questions (Write Answers Here Before Unit 1.0.4)
1. Why did `BadLayout` take **24 bytes** when its fields (`uint8_t`, `uint64_t`, `uint8_t`) only sum to 10 bytes?
2. What is the difference between a **minor** page fault and a **major** page fault—and why does `mlockall()` alone NOT guarantee zero latency spikes if you still call `malloc()` inside a hot loop?
3. Why did `probe_major_fault()` use a file-backed `mmap()` + `POSIX_FADV_DONTNEED` instead of just allocating 12 GB of RAM in a loop?

## Answers:
1. c++ wants to allocate uint64_t to memory address space divisible by 8 so it adds invisible padding between fields
2. minor fault = virtual memory assigned but RAM pages not assigned yet. major = needing to read pages from swap. Also adhoc uses of malloc also causes spikes in latencies.
3. Host machine had limited RAM so couldn't just allocate any size directly in RAM!
