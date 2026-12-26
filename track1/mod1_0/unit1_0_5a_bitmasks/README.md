# Unit 1.0.5a — Essential Bitmasking for Drivers, MMIO & Protocols

> **Track:** Track 1 · **Module:** 1.0 (Focused Mini-Unit before Unit 1.0.5 Lab)
> **Goal:** Build rock-solid comfort with *only* the bitmask patterns used constantly in Linux drivers, MMIO registers, and CAN/SOME/IP headers—step by step, zero skipped basics, zero leetcode bit tricks.
> **Files in this directory:**
> - [CMakeLists.txt](./CMakeLists.txt) — Strict C++17 build
> - [main.cpp](./main.cpp) — Visual lab using `std::bitset<8>` so you can *see* every bit move

---

## 1. Step-by-Step Guide (Only What Systems Code Actually Uses)

### 1.1 Bit Positions & Hex ↔ Binary Shortcut
Hardware registers are just 8-bit, 16-bit, or 32-bit integers where **each bit (or small group of bits) is a separate switch or setting**.
Bits are numbered **right to left, starting at 0**:

```text
Bit position:   7   6   5   4   3   2   1   0
Value (bin):    0   0   1   0   1   0   0   1   (= 0x29 = 41)
```

- **1 hex digit = 4 bits** (called a nibble):
  - `0x1` = `0001` (bit 0) · `0x2` = `0010` (bit 1) · `0x4` = `0100` (bit 2) · `0x8` = `1000` (bit 3)
  - `0xF` = `1111` (all 4 bits set) · `0xFF` = `1111 1111` (1 full byte)
- Example: `0x301` = `0011 0000 0001` → bits `9`, `8`, and `0` are `1`.

---

### 1.2 What Is `1U`? (And Why Always Unsigned?)
In C and C++:
- A plain number like `1` has type **signed `int`** (32 bits, where bit 31 is the `+`/`-` sign bit).
- Adding **`U`** (`1U`) makes it an **unsigned `int`**—all 32 bits are pure data bits, with **no sign bit**. *(For 64-bit masks you'll see `1ULL` or `uint64_t{1}`.)*

**Why systems code always writes `1U` (never plain `1`) in bitmasks:**
1. Shifting a signed `1` into bit 31 (`1 << 31`) is **Undefined Behavior** in C/C++ (overflows the sign bit!). `1U << 31` is 100% legal.
2. Right-shifting a negative signed integer can fill the top bits with `1`s instead of `0`s (*sign extension*). Unsigned integers always fill cleanly with `0`s.

---

### 1.3 Shifting Bits (`<<` and `>>`)
- **Left shift (`<< N`)** pushes every bit `N` places to the **left**, filling the right with `0`s.
  This is how we build a **mask** that points at **bit `N` only**:
  ```text
  1U      = 0000 0001   (bit 0)
  1U << 0 = 0000 0001   (bit 0 = 0x01)
  1U << 3 = 0000 1000   (bit 3 = 0x08)
  1U << 5 = 0010 0000   (bit 5 = 0x20)
  ```
- **Right shift (`>> N`)** pushes every bit `N` places to the **right**, dropping the bottom `N` bits and filling the left with `0`s (for unsigned types):
  ```text
  val      = 0110 0000   (bits 6 and 5 are 1)
  val >> 5 = 0000 0011   (now those two bits sit at bits 1 and 0 -> normal integer 3!)
  ```

---

### 1.4 The 3 Bitwise Operators: `|`, `&`, `~` (Stacked Vertically)
Unlike `&&` and `||` (which return a single `true`/`false`), bitwise `&`, `|`, and `~` operate **independently on every single bit column**.

#### A. SET a bit to `1` — Bitwise OR (`|`)
Rule per column: `1` wins (`anything | 1 = 1`), `0` keeps the original bit (`x | 0 = x`).
```text
  reg          = 0000 0001   (bit 0 is already ON)
| (1U << 3)    = 0000 1000   (mask for bit 3)
--------------------------
  result       = 0000 1001   (bit 3 turned ON; bit 0 stayed untouched!)
```
Shorthand: **`reg |= mask;`**

#### B. TEST / CHECK if a bit is `1` — Bitwise AND (`&`)
Rule per column: `1` only survives if **both** bits are `1` (`1 & 1 = 1`); `0` wipes the column (`x & 0 = 0`).
```text
  reg          = 0000 1001
& (1U << 3)    = 0000 1000   (mask isolates ONLY bit 3)
--------------------------
  result       = 0000 1000   (non-zero -> bit 3 IS set!)
```
If bit 3 had been `0`, the result would be `0000 0000` (`0`).
Idiom: **`(reg & mask) != 0U`** → `true` if set, `false` if clear.
*(Common bug: never check `(reg & mask) == 1`! For bit 3, `reg & mask` equals `8` (`0x08`), NOT `1`—only bit 0 equals `1`! Always compare `!= 0U`.)*

#### C. CLEAR a bit to `0` — Bitwise NOT (`~`) + AND (`&`)
`~` flips every `0` to `1` and every `1` to `0`.
So `~(1U << 3)` creates a mask that is **`1` everywhere EXCEPT bit 3**:
```text
   (1U << 3)   = 0000 1000
  ~(1U << 3)   = 1111 0111   ("keep every bit except bit 3")

  reg          = 0000 1001
& ~(1U << 3)   = 1111 0111
--------------------------
  result       = 0000 0001   (bit 3 cleared to 0; bit 0 stayed untouched!)
```
Shorthand: **`reg &= ~mask;`**

*(Note on `main.cpp`: When `reg` is `uint8_t`, C++ temporarily widens `~kBitReady` to a 32-bit `int` before assignment—that's why our strict `-Wconversion -Werror` build uses `static_cast<uint8_t>(~kBitReady)`. On 32-bit `uint32_t` registers, like PL011 in Unit 1.0.5, no cast is needed!)*

---

### 1.5 Multi-Bit Fields (Reading & Writing a Small Number Inside a Register)
Sometimes a register stores a 2-bit or 3-bit **number** (not a single yes/no flag)—for example, PL011 UART's word-length setting lives in **bits `[6:5]`** (`lsb = 5`, `width = 2`, holding values `0`..`3`).

#### How do we build a mask of `width` consecutive `1`-bits?
Look at the pattern:
- `width = 1`: `(1U << 1) - 1U` = `0b0010 - 1` = `0b0001` (`0x1`, one `1`-bit)
- `width = 2`: `(1U << 2) - 1U` = `0b0100 - 1` = `0b0011` (`0x3`, two `1`-bits)
- `width = 3`: `(1U << 3) - 1U` = `0b1000 - 1` = `0b0111` (`0x7`, three `1`-bits)
- In general: **`(1U << width) - 1U`** gives `width` ones at the bottom!

#### Reading bits `[6:5]` (`lsb = 5`, `width = 2`)
Suppose `reg = 1110 0001` (notice bit 7 is `1`—unrelated data above our field!):
1. **Shift right by `lsb` (`5`)** so our field moves down to bit 0:
   ```text
   reg      = 1110 0001
   reg >> 5 = 0000 0111   (bits [1:0] are our field 11, but bit 2 is leftover bit 7!)
   ```
2. **AND with `mask` (`0b0000 0011`)** to chop off everything above our 2 bits:
   ```text
     (reg >> 5) = 0000 0111
   & mask       = 0000 0011
   ------------------------
     result     = 0000 0011  (= 3!)
   ```
Formula: **`(reg >> lsb) & ((1U << width) - 1U)`**

#### Writing a new value into bits `[6:5]`
Why can't we just do `reg |= (new_val << 5)`?
Because if bits `[6:5]` currently hold `10` (`2`) and you OR in `01` (`1`), `10 | 01 = 11` (`3`) — **wrong!**
You must **clear** the field first, then **OR** the new value in:
```cpp
const uint32_t mask = (1U << width) - 1U;              // 0b11
reg = (reg & ~(mask << lsb)) | ((new_val & mask) << lsb);
//     └─── clear bits [6:5] ───┘   └── place new value ──┘
```

---

### 1.6 What We Intentionally Skip (0% Time)
No XOR swaps, no `x & (x - 1)` tricks, no bit-reversal puzzles, no two's-complement brain teasers. Everything in Sections 1.1–1.5 above covers ~95% of all bit manipulation in Linux drivers, U-Boot, CAN/SOME/IP parsers, and ARM datasheets.

---

## 2. Runnable Lab — Mode 1: Guided Hand-Type (WSL2 Ubuntu)

```bash
mkdir -p ~/automotive-labs/mod1_0/unit1_0_5a
cd ~/automotive-labs/mod1_0/unit1_0_5a
# Hand-type CMakeLists.txt and main.cpp here
cmake -S . -B build -G Ninja
cmake --build build
./build/unit1_0_5a
```
**What to observe:** Every line prints **both** binary (`std::bitset<8>`) and hex, so you can literally watch `|=` turn a bit on, `&= ~` turn a bit off, and `extract_field` pull out bits `[6:5]`.

---

## 3. Quick Practice (Modes 2 & 3)

### Mode 2 — Fill-in-the-Blanks (`TODO` in `main.cpp`)
Fill in the 2 `TODO` lines inside `extract_field()` in [main.cpp](./main.cpp). Verify `read [6:5]` prints `3` (and try changing `reg` to have bit 7 set too, like `reg |= kBitError;`, to confirm bit 7 doesn't leak into `read [6:5]`!).

### Mode 3 — From Scratch
Add 4–5 lines at the end of `main()` starting with `uint8_t flags = 0x05U;` (`0000 0101`):
1. Check if bit 2 (`1U << 2U`) is set (should print `1` / `true`).
2. Clear bit 0 (`1U << 0U`) and set bit 4 (`1U << 4U`).
3. Print the resulting `flags` using `print_reg` — confirm you get `bin=00010100 hex=0x14`.

Once that clicks, jump back to [Unit 1.0.5](../unit1_0_5/README.md) — `Pl011Regs` and its `main.cpp` will read like plain English!
