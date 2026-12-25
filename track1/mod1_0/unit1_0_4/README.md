# Unit 1.0.4 — Concurrency, `std::atomic`, Lock-Free SPSC Ring Buffer & Static Analysis

> **Track:** Track 1 · **Module:** 1.0 (Foundations Bridge)
> **Goal:** Understand CPU reordering, C++17 `acquire`/`release` memory ordering, cache-line false sharing, ThreadSanitizer (TSan), and static analysis (`clang-tidy` + `cppcheck`).
> **Files in this directory:**
> - [CMakeLists.txt](./CMakeLists.txt) — Strict C++17 + `ENABLE_TSAN` toggle + `compile_commands.json`
> - [main.cpp](./main.cpp) — Mode 1 (Guided Hand-Type): lock-free SPSC ring buffer + false-sharing microbenchmark

---

## 1. Mental Model & Theory

1. **Why Plain Variables Break Across Threads:** Both the compiler *and* CPU (store buffers, out-of-order execution) can reorder independent reads/writes. Even if Thread 1 writes `buf[w] = item` before `write_idx = next_w`, Thread 2 could observe the new `write_idx` *before* the new `buf[w]`—reading stale garbage!
2. **Acquire / Release (`std::atomic`):**
   - `store(..., memory_order_release)` says: *"All memory writes I did BEFORE this store must become visible before any thread sees this store."*
   - `load(memory_order_acquire)` says: *"Once I see that released value, I am guaranteed to see all writes the producer made before its release."*
   - `memory_order_relaxed` guarantees atomicity (no torn reads) **only**, with zero ordering guarantees.
   - `memory_order_seq_cst` (default) adds a global total order across all threads—safest, slightly heavier on ARM64.
3. **False Sharing:** CPUs move RAM into L1 cache in **64-byte cache lines**. If Core 0 writes `counter.a` and Core 1 writes `counter.b` on the *same* 64-byte line, cache-coherency traffic (MESI invalidations) bounces that line back and forth—making two independent counters run 3–10× slower! `alignas(64)` puts them on separate lines.

**Cloud Anchor:** Think of `acquire`/`release` like writing an immutable object to S3 and then atomically publishing its key in DynamoDB—readers never see a half-written payload.

---

## 2. Runnable Lab — Mode 1: Guided Hand-Type (WSL2 Ubuntu)

Create the folder and **hand-type** `CMakeLists.txt` and `main.cpp` (referring to the files here—no `cp -r`!):
```bash
mkdir -p ~/automotive-labs/mod1_0/unit1_0_4
cd ~/automotive-labs/mod1_0/unit1_0_4
# Hand-type CMakeLists.txt and main.cpp here
```

### Step A — Verify Thread Safety Under TSan
```bash
cmake -S . -B build-tsan -G Ninja -DENABLE_TSAN=ON
cmake --build build-tsan
./build-tsan/unit1_0_4
```
**Observe:** Zero TSan warnings, `mismatches=0`.

### Step B — Fault Injection (Break It Deliberately!)
In `SpscRing`:
1. Temporarily change `write_idx_` and `read_idx_` from `std::atomic<std::size_t>` to plain `std::size_t` (or change `release`/`acquire` to `memory_order_relaxed`), rebuild `build-tsan`, and run `./build-tsan/unit1_0_4`.
2. Watch **TSan** immediately report `WARNING: ThreadSanitizer: data race` showing both conflicting stacks!
3. Revert back to `std::atomic` with `acquire`/`release`.

### Step C — Feel False Sharing (Without TSan Overhead)
Remember our benchmarking rule: **never benchmark with sanitizers ON**. Build cleanly without TSan:
```bash
cmake -S . -B build-rel -G Ninja -DENABLE_TSAN=OFF
cmake --build build-rel
./build-rel/unit1_0_4
```
**Observe:** `[Padded - alignas(64)]` should beat `[Packed - false sharing]` dramatically (often 3–6× faster on Ryzen 7 6800H!).

### Step D — Static Analysis (`clang-tidy` & `cppcheck`)
```bash
clang-tidy -p build-rel main.cpp --checks='bugprone-*,concurrency-*,performance-*,modernize-*,-modernize-use-trailing-return-type'
cppcheck --enable=warning,performance,portability --std=c++17 main.cpp
```
*(Standards note: Open-source `cppcheck` catches great general bugs, but does **not** include Cppcheck Premium's full **MISRA C++:2023** compliance matrix—never call a free `cppcheck` run "MISRA-compliant" in a design review.)*

---

## 3. Practice Exercises (Modes 2 & 3)

### Mode 2 — Fill-in-the-Blanks (`TODO`: Add `approx_size()` to `SpscRing`)
Add this helper inside `SpscRing` by replacing the blanks, then verify under TSan:
```cpp
[[nodiscard]] std::size_t approx_size() const noexcept {
    const std::size_t w = write_idx_.load(/* TODO: memory order */);
    const std::size_t r = read_idx_.load(/* TODO: memory order */);
    return (w - r) & kMask; // Works cleanly when Capacity is power of 2!
}
```

### Mode 3 — From Scratch (No Solution Shown Upfront)
Write a small ~20-line standalone program (or function) using **`std::mutex` + `std::lock_guard`** where two threads each increment a shared non-atomic `uint64_t` 100,000 times:
1. Run it *without* the lock under TSan and watch TSan catch the data race.
2. Add `std::lock_guard<std::mutex>` and prove TSan passes cleanly with final count `200000`.

---

## 4. Check Questions (Write Answers Here Before Unit 1.0.5)
1. Why did `SpscRing::try_push` need `memory_order_release` on `write_idx_.store(...)` instead of `memory_order_relaxed`?
2. Why does `SpscRing` only work safely for **one** producer and **one** consumer (what breaks if two producer threads call `try_push` concurrently)?
3. Why did `PackedCounters` run slower than `PaddedCounters` even though Thread 1 only touched `a` and Thread 2 only touched `b`?

## Answers:
1. 
2. 
3. 
