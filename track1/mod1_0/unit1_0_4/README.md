# Unit 1.0.4 — Concurrency, `std::atomic`, Lock-Free SPSC Ring Buffer & Static Analysis

> **Track:** Track 1 · **Module:** 1.0 (Foundations Bridge)
> **Goal:** Understand CPU reordering, C++17 `acquire`/`release` memory ordering, cache-line false sharing, ThreadSanitizer (TSan), and static analysis (`clang-tidy` + `cppcheck`).
> **Files in this directory:**
> - [CMakeLists.txt](./CMakeLists.txt) — Strict C++17 + `ENABLE_TSAN` toggle + `compile_commands.json`
> - [main.cpp](./main.cpp) — Mode 1 (Guided Hand-Type): lock-free SPSC ring buffer + false-sharing microbenchmark

---

## 1. Mental Model & Theory

### 1.1 Why Plain Variables Break Across Threads
Two independent layers can reorder your code without changing single-threaded behavior:
1. **The Compiler:** While optimizing (`-O2`), it may reorder reads/writes to unrelated variables or keep a value cached in a CPU register so another thread's update is never noticed.
2. **The CPU:** Modern cores use **store buffers** (writes sit in a local buffer before reaching L1 cache) and **out-of-order execution**. Even if Thread 1 executes `buf[w] = item;` before `write_idx = next_w;`, Thread 2 can observe the new `write_idx` *before* the new `buf[w]`—reading stale garbage.

In C++17, a plain variable read+write across two threads without synchronization is **Undefined Behavior (a data race)**—not just "occasionally stale."

### 1.2 What `std::atomic<T>` Actually Gives You (Two Separate Jobs)
Think of `std::atomic<T>` as solving **two distinct problems**—and its `memory_order` parameter controls the second one:

1. **Atomicity (No Torn Reads/Writes):** A single load/store (or read-modify-write like `fetch_add(1)`) happens indivisibly from every core's point of view. You never read half of an old 64-bit value and half of a new one.
   - *Why `volatile` is NOT a substitute:* `volatile` only tells the compiler not to optimize away a single load/store (essential for hardware MMIO registers in Unit 1.0.5). It gives **no** atomicity guarantee for `x++` and **no** cross-core ordering fence.
2. **Ordering / Visibility (Preventing Reordering):** By passing a `std::memory_order`, you tell both the compiler *and* the CPU which surrounding memory operations are forbidden from moving across that atomic operation.

| Memory Order | Guarantee | Analogy / Mental Model | Typical Use |
|---|---|---|---|
| `memory_order_relaxed` | **Atomicity only.** Zero ordering guarantees on surrounding reads/writes. | Incrementing an isolated Prometheus counter where no other data depends on it. | Statistics counters, or loading an index that **only your own thread** writes. |
| `memory_order_release` *(store)* | All reads/writes **before** this store in the current thread cannot move **after** it. | *"Commit the payload first, then flip the `ready = true` flag."* | Producer publishing data (`write_idx_.store(next_w, release)`). |
| `memory_order_acquire` *(load)* | All reads/writes **after** this load in the current thread cannot move **before** it. | *"Wait until `ready == true`, then read the payload."* | Consumer checking for published data (`write_idx_.load(acquire)`). |
| `memory_order_seq_cst` *(default)* | Everything in `acquire`/`release`, **plus** a single global total order agreed on by **all** threads across the entire program. | A single linearized Raft log—every observer agrees on the exact order of every `seq_cst` op. | Default when learning or when multiple independent atomics must be observed in one consistent global order. |

*(There is also `memory_order_acq_rel` for read-modify-write ops like `compare_exchange` that both acquire and release, and `memory_order_consume`, which is widely discouraged/avoided in practice.)*

### 1.3 How `acquire` + `release` Pair Up ("Synchronizes-With")
A `release` store in Thread A and an `acquire` load in Thread B **must touch the same atomic variable** to form a **happens-before** edge:

```text
Thread A (Producer)                      Thread B (Consumer)
-------------------                      -------------------
buf_[w] = item;              (1)
write_idx_.store(next_w,     (2) ──►     w = write_idx_.load(acquire);  (3)
                 release);               // Sees next_w ⇒ guaranteed to see (1)!
                                         out = buf_[r];                 (4)
```
Because `(2)` **synchronizes-with** `(3)`:
- `(1)` **cannot** sink below `(2)`.
- `(4)` **cannot** float above `(3)`.
- Therefore, when Thread B reads `buf_[r]`, it is **mathematically guaranteed** to see the exact `item` Thread A wrote—**with zero mutexes or syscalls**.

### 1.4 How the SPSC Ring Buffer Works (Power of 2 & Sacrificing 1 Slot)
A **ring buffer** is a fixed-size array bent into a circle using two single-writer cursors:
- `write_idx_` — next slot the producer will write to (only producer moves it).
- `read_idx_` — next slot the consumer will read from (only consumer moves it).

1. **Why `next_w == read_idx_` means FULL (and `r == write_idx_` means EMPTY):**
   Suppose `Capacity = 4` (slots `0, 1, 2, 3`), starting empty at `r = 0, w = 0`:
   - Push A → `buf[0] = A`, `w = 1`
   - Push B → `buf[1] = B`, `w = 2`
   - Push C → `buf[2] = C`, `w = 3`
   - Try Push D → `next_w = (3 + 1) & 3 = 0`. Since `next_w == r` (`0 == 0`), we stop and return `false` (**FULL**).
   
   If we allowed Push D into `buf[3]`, `w` would wrap to `0`—making **full** (`w == r`) look identical to **empty** (`w == r`). A shared `count_` variable would require *both* threads to mutate it, breaking the lock-free single-writer rule. Sacrificing **1 slot** (`Capacity - 1` usable slots) avoids any shared counter.

2. **Why `Capacity` must be a power of 2:**
   Wrapping around with `% Capacity` uses integer division (slow—often 10–30+ cycles). When `Capacity` is a power of 2 (e.g., `4 = 0b100`, `1024 = 0b10000000000`), `kMask = Capacity - 1` is all `1`s in binary (`3 = 0b011`, `1023 = 0b01111111111`), so `(w + 1) & kMask` gives the exact same wrap-around in **1 CPU cycle**.

*(You will see this exact pattern across low-level systems: Linux `kfifo`, CAN RX rings, `io_uring`, and VirtIO virtqueues in Module 1.4.)*

### 1.5 Reading `SpscRing::try_push` Statement by Statement
Here is what every single line of `try_push` in [main.cpp](./main.cpp) actually *means* in plain English:

1. **`const std::size_t w = write_idx_.load(std::memory_order_relaxed);`**
   - *What `.load(...)` does:* Reads the current integer value stored inside the atomic variable `write_idx_` into local variable `w` (an atomic read—no torn bits).
   - *What `relaxed` means here:* *"Just give me the current number; don't add any ordering fence."* This is safe **only** because the producer thread is the **sole writer** of `write_idx_`, so it already owns the latest value—nobody else can change `write_idx_` behind its back.
2. **`const std::size_t next_w = (w + 1) & kMask;`**
   - *Ring wrap-around math:* Advances the write cursor by 1. Because `Capacity` is a power of 2 (e.g., `1024`), `& (Capacity - 1)` is a fast bitwise wrap-around equivalent to `(w + 1) % Capacity` (so index `1023 + 1` wraps back to `0`).
3. **`if (next_w == read_idx_.load(std::memory_order_acquire)) { return false; }`**
   - *Full check:* Because we leave 1 slot empty to tell "full" apart from "empty" (`write_idx_ == read_idx_`), if advancing `w` would collide with `read_idx_`, the buffer is full—fail fast and return `false` instead of overwriting unread data.
   - *What `acquire` means here:* *"Read the consumer's `read_idx_`, and synchronize with the consumer's `release` store to it."* This guarantees the consumer has **already finished copying data out of `buf_[next_w]`** before we move on and potentially overwrite that slot on a future push.
4. **`buf_[w] = item;`**
   - *Plain non-atomic write:* Writes the payload into slot `w`. Notice `buf_` itself doesn't need to be atomic! Why? Because the producer and consumer never touch the *same* slot simultaneously—the index handoff enforces exclusive ownership of each slot.
5. **`write_idx_.store(next_w, std::memory_order_release);`**
   - *What `.store(val, ...)` does:* Atomically writes `next_w` into `write_idx_`, making the new slot visible to the consumer.
   - *What `release` means here:* *"Flush/order all my earlier writes—specifically `buf_[w] = item`—so that they are guaranteed to be visible **before** any thread that reads `next_w` with `acquire` sees it."* Without `release`, the CPU could publish `next_w` first and let the consumer read stale garbage from `buf_[w]`.
6. **`return true;`**
   - Tells the caller the item is now safely published in the ring.

*(Notice a subtle architectural trap for Track 1: **x86_64** has a strong hardware memory model—stores aren't reordered with other stores—so forgetting `release`/`acquire` often **accidentally passes** tests on your Ryzen laptop. **ARM64** is weakly ordered and **will** reorder them on real silicon! That is why ThreadSanitizer (TSan) matters.)*

### 1.6 Cost & False Sharing
- **CPUs move RAM into L1 cache in 64-byte cache lines.** Even if Core 0 writes `counter.a` and Core 1 writes `counter.b`, if both live on the **same** 64-byte line, cache-coherency traffic (MESI invalidations) bounces that line between cores—making two independent counters run 3–10× slower! `alignas(64)` forces them onto separate cache lines.
- On **ARM64**, `memory_order_seq_cst` typically emits stricter barrier/load-acquire/store-release instructions than `acquire`/`release`, and `relaxed` emits plain loads/stores. In real-time code, you want the *weakest ordering that is still provably correct*—never weaker.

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
> **WSL2 Kernel 6.6 + GCC 11 Note:** If you see `FATAL: ThreadSanitizer: unexpected memory mapping`, Linux 6.6's 32-bit ASLR entropy confuses GCC 11's TSan runtime. Run with ASLR disabled for that command:
> ```bash
> setarch x86_64 -R ./build-tsan/unit1_0_4
> ```
> *(Or run `sudo sysctl vm.mmap_rnd_bits=28` for the current WSL2 session.)*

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
Write a small ~15-line standalone program using two `std::thread`s that each increment a shared counter `100,000` times:
1. Start with a plain non-atomic `uint64_t counter = 0;` (`++counter;`), run under TSan (`setarch x86_64 -R`), and watch TSan catch the data race (and check if the final count drops below `200000`).
2. Change it to `std::atomic<uint64_t>` using `fetch_add(1, std::memory_order_relaxed)` and prove TSan passes cleanly with final count **`200000`**.
*(We'll cover `std::mutex` + `std::lock_guard` separately before/during Module 1.2 kernel locking.)*

---

## 4. Check Questions (Write Answers Here Before Unit 1.0.5)
1. Why did `SpscRing::try_push` need `memory_order_release` on `write_idx_.store(...)` instead of `memory_order_relaxed`?
2. Why does `SpscRing` only work safely for **one** producer and **one** consumer (what breaks if two producer threads call `try_push` concurrently)?
3. Why did `PackedCounters` run slower than `PaddedCounters` even though Thread 1 only touched `a` and Thread 2 only touched `b`?

## Answers:
1. relaxed does not guarantee order of operations and since try_push needs to make sure consumer has done working, it neess to do release so prior writes are published. Also the release also makes sure we stop consumer from reading value which will become stale.
2. The assumption is that only one actor writes to the write_idx hence we only care about consumers finishing up reading so producer can write. IF 2 producers, they can write to same slot.
3. PackedCounters did not optimise for cache lines being shared across cores. The full struct was inside the same 64 byte cache line being moved around from core to core. In padded one, a and b both were in different lines so each core got it's own cache line
