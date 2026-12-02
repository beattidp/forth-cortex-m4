# Design Plan: `SEARCH` + `LOCALS` Word Sets (Forth 2012)

- **Date**: 2026-12-02
- **Baseline**: `v2.1-flash-dict` (`5911b3a`)
- **Primary Test Target**: **Olimex STM32-E407** (`STM32F407ZGT6`, 168 MHz, 128 KB SRAM1, 1 MB Flash, microSD slot present)
- **Portability**: 100% board-agnostic kernel changes — compiles and runs identically on **ST Nucleo-G474RE** and **Olimex STM32-E407**.

---

## 1. Goals & Scope

Implement full **ANS Forth 94 / Forth 2012** compliance for both the **Search-Order (`SEARCH` + `SEARCH-EXT`)** and **Locals (`LOCALS` + `LOCALS-EXT`)** word sets, plus full `FLASH-SAVE` compatibility for words compiled with locals:

1. **`SEARCH` (9 base + 5 ext = 14 words)**:
   - Base: `FORTH-WORDLIST`, `WORDLIST`, `GET-CURRENT`, `SET-CURRENT`, `DEFINITIONS`, `GET-ORDER`, `SET-ORDER`, `SEARCH-WORDLIST`, `FIND`
   - Ext: `ALSO`, `FORTH`, `ONLY`, `ORDER`, `PREVIOUS`
   - Helper: `VOCABULARY` (convenience wrapper over `WORDLIST`), `WORDS` updated to list the top wordlist in the search order.
2. **`LOCALS` (1 base + 2 ext + `TO`)**:
   - Base: `(LOCAL)`
   - Ext: `LOCALS|` (ANS 94), `{:` (Forth 2012 `{: a b | c -- d :}`)
   - Mutation: `TO` (local variable assignment; extensible to `VALUE`)
   - Runtime primitives: `(LALLOC)`, `(LFREE)`, `(L@)`, `(L!)`
3. **Future Synergy (E407 SD Card)**:
   - With `SEARCH` and `LOCALS` in place, subsequent **SDIO microSD / `BLOCK` / `FILE`** drivers on the Olimex E407 can be cleanly isolated into dedicated `SD` / `FAT` wordlists and written in readable Forth using `{: ... :}` locals.

---

## 2. Memory Map & User Area Extensions

The existing User Area (`UP = 0x20001040`–`0x200010FF`, 192 bytes = 48 cells) currently uses only slots `0..10`, and `0x20000000`–`0x20000FFF` (4 KB) currently uses only 28 bytes of `.bss`. Both `SEARCH` and `LOCALS` fit cleanly with **zero impact** on the 84 KB RAM dictionary (`0x20002000`–`0x20016FFF`) or 24 KB VDP area (`0x20018000`–`0x2001DFFF`).

### 2.1 User Area Slots (`UP = 0x20001040`)

| Slot | Offset | Name | Initial Value | Purpose |
| :---: | :---: | :--- | :--- | :--- |
| 0–10 | `+0..+40` | *(existing)* | *(unchanged)* | `U0`, `>IN`, `BASE`, `STATE`, `DP`, `'SOURCE`, `LATEST` (= `FORTH-WORDLIST` head), `HP`, `LP`, `VDP` |
| **11** | `+44` | `CURRENT` | `0x2000105C` (`UP+28`) | Compilation wordlist `wid` (points to `LATEST` cell by default) |
| **12** | `+48` | `ORDER#` | `1` | Number of wordlists in search order (`0..16`) |
| **13** | `+52` | `LASTNFA` | `ROM_LATEST` (or `EXT_LATEST`) | NFA of most recently created word (for `HIDE`/`REVEAL`/`IMMEDIATE`/`(DOES>)`/`RECURSE`/`CONSTANT`) |
| **14** | `+56` | `LOCSP` | `0x20001000` | Dedicated Runtime Locals Stack Pointer (grows downward) |
| **15** | `+60` | `LOCAL#` | `0` | Number of active compile-time locals (`0..16`) in current definition |
| **16–31** | `+64..+124` | `CONTEXT[0..15]` | `CONTEXT[0] = UP+28` | Search-order stack (16 `wid` cells; index `ORDER#-1` is searched first) |

> **Boot initialization**: `forth_cold` copies 16 cells from `uinit_data` (`UP+0..+60`), sets `CONTEXT[0] = UP + 28` (`FORTH-WORDLIST`), and if a valid Flash Extended Dictionary is discovered at `0x08010000`, updates both `LATEST` (`UP+28`) and `LASTNFA` (`UP+52`) to `EXT_LATEST`.

### 2.2 Dedicated Locals SRAM Regions (`0x20000800`–`0x20000FFF`)

| Address Range | Size | Purpose |
| :--- | :---: | :--- |
| `0x20000800`–`0x20000BFF` | 1 KB | **Compile-time Local Names Table**: 16 entries × 32 bytes (1-byte length + up to 31 ASCII chars) + metadata (`n_init`, `n_total`). Cleared on `;`, `DOES>`, `ABORT`, `QUIT`. |
| `0x20000C00`–`0x20000FFF` | 1 KB | **Runtime Locals Stack** (`LOCSP` starts at `0x20001000`, grows downward; 256 cells = deep recursion support). Reset to `0x20001000` on `ABORT` and `QUIT`. |

---

## 3. Architecture of `SEARCH` (Search-Order Word Set)

### 3.1 Wordlist Representation
- A **wordlist identifier (`wid`)** is simply the 32-bit cell address holding the head NFA of that wordlist's linked list (`0` = empty wordlist).
- **`FORTH-WORDLIST`** returns `UP + 28` — the exact `LATEST` cell already used by the ROM kernel and `FLASH-SAVE`.
- **`WORDLIST ( -- wid )`** aligns `DP`, compiles `0 ,` (or allocates 1 cell), and returns its address.

### 3.2 Core Refactoring (`kernel/src/forth_m4_high.inc`)
1. **`SEARCH-WORDLIST ( c-addr u wid -- 0 | xt 1 | xt -1 )`**:
   - Walks the LFA chain starting at `wid @`.
   - Compares `(c-addr u)` against each entry's name (skipping entries with bit 7 `HIDE` flag set, since `count & 0x80` never matches `u < 128`).
   - Returns `xt 1` (immediate), `xt -1` (normal), or `0` (not found).
2. **`FIND ( c-addr -- c-addr 0 | xt 1 | xt -1 )`**:
   - Iterates `i = ORDER# - 1` down to `0`, calling `c-addr COUNT CONTEXT[i] SEARCH-WORDLIST`.
   - Returns the first match, or `c-addr 0` if not found in any wordlist in the search order.
3. **`CREATE` & Defining Words**:
   - `CREATE` links LFA to `CURRENT @ @`, writes the new NFA into both `CURRENT @ !` and `LASTNFA !`.
   - `HIDE`, `REVEAL`, `IMMEDIATE`, `(DOES>)`, `RECURSE`, `CONSTANT`, `USER` read `LASTNFA @` instead of `LATEST @` so they work identically regardless of which wordlist is `CURRENT`.
4. **`WORDS`**:
   - Lists the wordlist on top of the search order (`ORDER# @ 0> IF CONTEXT[ORDER#-1] @ ...`).
5. **Search-Order Words (`SEARCH` + `SEARCH-EXT`)**:
   - `GET-CURRENT`, `SET-CURRENT`, `DEFINITIONS`, `GET-ORDER`, `SET-ORDER` (handling `n = -1` → reset to `FORTH-WORDLIST 1`, `n = 0` → empty order, `n > 16` → abort), `ONLY`, `FORTH`, `ALSO`, `PREVIOUS`, `ORDER`, and helper `VOCABULARY`.

### 3.3 Interaction with `FLASH-SAVE`
- Because `FORTH-WORDLIST` **is** `LATEST` (`UP+28`), existing `FLASH-SAVE` continues to work unchanged for all words defined in `FORTH-WORDLIST`.
- Words in custom RAM wordlists live in `[0x20002000 .. DP)`. In Phase 1, `FLASH-SAVE` will remain scoped to `FORTH-WORDLIST` (with a clear check if `CURRENT != FORTH-WORDLIST`); persisting custom wordlists across power cycles can be added as a clean follow-up in `forth_flash.inc` by storing a wordlist directory in VDP/Flash header.

---

## 4. Architecture of `LOCALS` (Locals Word Set)

### 4.1 Why a Dedicated Locals Stack + Automatic `EXIT` Cleanup?
Storing locals on the hardware/Forth Return Stack (`RSP`) breaks or complicates `>R`, `R>`, `R@`, and `DO`/`LOOP` inside definitions that use locals. Using a **dedicated Locals Stack (`LOCSP` at `0x20001000`)** completely eliminates those conflicts.

Even better, to guarantee **zero local-frame leaks on early `EXIT`** (e.g., `IF ... EXIT THEN`) without slowing down words that don't use locals:
- At runtime, `(LALLOC)` pushes a single return-address pointer (`lfree_trampoline`) onto `RSP` right above the caller's saved `f_ip`.
- When the definition finishes—whether via `;` or any early `EXIT`—`EXIT` pops `lfree_trampoline` into `f_ip`, which runs `(LFREE)` and then `EXIT` to return to the real caller!

```text
Locals Stack Frame (grows downward from 0x20001000):
  [LOCSP + 0]            = saved previous LOCSP
  [LOCSP + 4]            = local #0  (first declared / rightmost or leftmost per spec)
  [LOCSP + 8]            = local #1
  ...
  [LOCSP + 4*n_total]    = local #(n_total - 1)

Return Stack (RSP) during execution of a word with locals:
  [RSP + 0]              = lfree_trampoline  (runs: (LFREE), EXIT)
  [RSP + 4]              = caller's f_ip
```

### 4.2 Low-Level Assembly Primitives (`kernel/src/forth_m4_prim.inc`)

Only **4 small Thumb-2 primitives** (~35 instructions total):

1. **`(LALLOC)`** (inline 32-bit cell = `(n_init << 16) | n_total`):
   - Reads `param = [f_ip], #4`; extracts `n_total = param & 0xFFFF`, `n_init = param >> 16`.
   - Loads `old_locsp = [up, #56]`, allocates `(n_total + 1) * 4` bytes on locals stack (`new_locsp = old_locsp - (n_total + 1) * 4`).
   - Stores `old_locsp` at `[new_locsp + 0]`.
   - Pops `n_init` values from `PSP` (`tos`, then `[psp], #4`, ...) into local slots `n_init-1` down to `0` (so in `{: a b c :}`, `c` receives TOS, `b` receives NOS, `a` receives 3rd item — matching Forth 2012 §13.6.2.2550!).
   - Zero-fills uninitialized local slots `n_init .. n_total-1`.
   - Saves `new_locsp` to `[up, #56]`.
   - Pushes `lfree_trampoline` onto `RSP` (`str t1, [rsp, #-4]!`).
2. **`(LFREE)`**:
   - `ldr t1, [up, #56]` → `ldr t1, [t1]` → `str t1, [up, #56]` → `next`.
   - `lfree_trampoline: .long LFREE, EXIT`.
3. **`(L@)`** (inline 32-bit cell = byte offset `k = (idx + 1) * 4`):
   - Pushes current `tos` to `PSP`, loads `t1 = [up, #56]`, `ldr t2, [f_ip], #4`, `ldr tos, [t1, t2]`, `next`.
4. **`(L!)`** (inline 32-bit cell = byte offset `k = (idx + 1) * 4`):
   - Loads `t1 = [up, #56]`, `ldr t2, [f_ip], #4`, `str tos, [t1, t2]`, pops new `tos` from `[psp], #4`, `next`.

### 4.3 Compile-Time Parser & Compiler Hooks (`kernel/src/forth_m4_high.inc`)

1. **`LOCAL-FIND ( c-addr u -- offset true | false )`**:
   - Searches the 16-entry compile-time local table (`0x20000800`) when `LOCAL# @ > 0`.
2. **`INTERPRET` hook**:
   - In compile state (`STATE @ <> 0`), before calling `FIND`, if `LOCAL# @ > 0`, calls `DUP COUNT LOCAL-FIND`. If found, compiles `(L@)` + `offset` and loops!
   - If not a local, falls through to normal `FIND` / `?NUMBER`.
3. **`(LOCAL) ( c-addr u -- )`**:
   - If `u > 0`: appends `(c-addr u)` to compile-time local table, increments `LOCAL#`, increments `n_init` (for ANS 94 `(LOCAL)` / `LOCALS|`, every local is stack-initialized; note ANS 94 `(LOCAL)` receives names in reverse stack order if called directly, while `{:` handles left-to-right stack order cleanly!).
   - If `u = 0`: emits `(LALLOC)` followed by `(n_init << 16) | n_total`.
4. **`LOCALS|`** (immediate, ANS 94):
   - Loops parsing space-delimited tokens until `|`, calling `(LOCAL)` for each, then `0 0 (LOCAL)`.
5. **`{:`** (immediate, Forth 2012):
   - Parses tokens until `:}`:
     - Mode 0 (before `|` or `--`): initialized locals (`a b c` — `a` gets deepest, `c` gets TOS).
     - Mode 1 (after `|`, before `--`): zero-initialized locals (`| x y`).
     - Mode 2 (after `--`, before `:}`): ignored output comment.
   - Emits `(LALLOC)` + `(n_init << 16) | n_total`.
6. **`TO`** (immediate):
   - Parses next name; if in compile state and found by `LOCAL-FIND`, compiles `(L!)` + `offset`.
7. **Cleanup hooks**:
   - `;` and `DOES>`: set `0 LOCAL# !`.
   - `ABORT` and `QUIT`: set `0 LOCAL# !` and `0x20001000 LOCSP !`.

### 4.4 `FLASH-SAVE` Compatibility (`kernel/src/forth_flash.inc`)
- In `forth_flash.inc`'s colon-thread scanner, add `(LALLOC)`, `(L@)`, and `(L!)` alongside `LIT` so the relocator skips their 1 inline 32-bit parameter cell verbatim instead of treating it as an XT.
- Result: **Words written with `{: ... :}` or `LOCALS|` can be saved to Flash via `FLASH-SAVE` and survive hardware reset!**

---

## 5. Implementation Steps & Verification Plan

### Step-by-Step Execution
1. **Step 1 — User Area & Boot (`forth_kernel.S`, `forth_m4_prim.inc`)**:
   - Add `CURRENT`, `ORDER#`, `LASTNFA`, `LOCSP`, `LOCAL#`, `CONTEXT[0..15]` initialization in `uinit_data` and `forth_cold`.
   - Add the 4 locals primitives: `(LALLOC)`, `(LFREE)`, `(L@)`, `(L!)` + `lfree_trampoline`.
2. **Step 2 — `SEARCH` Word Set (`forth_m4_high.inc`)**:
   - Refactor `CREATE`, `HIDE`, `REVEAL`, `IMMEDIATE`, `(DOES>)`, `RECURSE`, `CONSTANT`, `USER`, `FIND`, `WORDS`.
   - Implement all 14 `SEARCH` + `SEARCH-EXT` words + `VOCABULARY`.
3. **Step 3 — `LOCALS` Word Set (`forth_m4_high.inc`, `forth_flash.inc`)**:
   - Implement compile-time local table helpers, `INTERPRET` hook, `(LOCAL)`, `LOCALS|`, `{:`, `TO`, and `;`/`DOES>`/`ABORT`/`QUIT` cleanup.
   - Add `(LALLOC)`/`(L@)`/`(L!)` inline-cell skip to `forth_flash.inc`.
4. **Step 4 — Build & Hardware Verification (Olimex STM32-E407 + Nucleo-G474RE build check)**:
   - Build both PlatformIO environments (`olimex_e407`, `nucleo_g474re`).
   - Flash **Olimex STM32-E407** and run a comprehensive automated test suite (`tests/test_search_locals.py`) verifying:
     - All 14 `SEARCH`/`SEARCH-EXT` words (wordlist isolation, shadowing, `GET-ORDER`/`SET-ORDER`, `-1 SET-ORDER`, `ALSO`/`PREVIOUS`/`ONLY`/`FORTH`/`ORDER`, `DEFINITIONS`, `SEARCH-WORDLIST`).
     - All `LOCALS` forms (`(LOCAL)`, `LOCALS|`, `{: a b | c -- d :}`), argument ordering, `TO` mutation, coexistence with `DO`/`LOOP`/`I`/`J` and `>R`/`R>`, early `EXIT` frame cleanup (verifying `LOCSP` returns to `0x20001000`), recursive functions with locals (e.g., factorial/Fibonacci), and `FLASH-SAVE` + reset persistence of words using locals.
5. **Step 5 — Documentation & Release**:
   - Update `doc/specification.md`, `doc/user-manual.md`, create `doc/features/09_search_and_locals.md`, log work in `doc/worklogs/`, and commit.
