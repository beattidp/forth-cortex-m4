# Plan: Persistent Flash Extended Dictionary (STM32G474RE & STM32F407ZG)

- **Date**: 2026-12-01
- **Status**: Proposed (Awaiting Design Confirmation)
- **Targets**: ST Nucleo-G474RE (`STM32G474RET6`) & Olimex STM32-E407 (`STM32F407ZGT6`)

---

## 1. Hardware Flash Architecture Comparison

Both MCUs support full self-programming (In-Application Programming / IAP) from pure Thumb-2 assembly, but their Flash controllers and erase/write rules differ significantly.

| Property | **Nucleo-G474RE (`STM32G474RET6`)** — RM0440 Ch. 3 (Cat. 3) | **Olimex STM32-E407 (`STM32F407ZGT6`)** — RM0090 Ch. 3 |
| :--- | :--- | :--- |
| **Total Flash** | 512 KB (`0x08000000`–`0x0807FFFF`) | 1024 KB (`0x08000000`–`0x080FFFFF`) |
| **Erase Granularity** | **Uniform Page Erase**: **2 KB pages** in Dual-Bank (`DBANK=1`, 2×128 pages) or **4 KB pages** in Single-Bank (`DBANK=0`, 128 pages) | **Non-Uniform Sector Erase** (12 sectors): Sectors 0–3 = **16 KB**, Sector 4 = **64 KB**, Sectors 5–11 = **128 KB** |
| **Minimum Write Width** | **Strictly 64-bit double-word** (8-byte aligned, 2×32-bit writes) with **8-bit hardware ECC** | **8-, 16-, or 32-bit** (`PSIZE = 10b` for **x32 word** at 2.7–3.6 V; x64 requires external 8–9 V `VPP` — do not use) |
| **Overwrite Rule** | **No partial re-writes** (ECC): writing to a non-erased (`!= 0xFFFFFFFF_FFFFFFFF`) double-word triggers `PROGERR` (except all-zeros) | Standard NOR rule (`1 → 0` allowed), but word-aligned clean writes after sector erase are recommended |
| **Bank / RWW Support** | **Dual-bank RWW** when `FLASH_OPTR.DBANK=1` (Bank 1: `0x08000000`, Bank 2: `0x08040000`); can erase/program Bank 2 while executing from Bank 1 | **Single-bank only** (no RWW); any Flash read/fetch while `BSY=1` stalls the AHB bus until the erase/program completes |
| **Flash Base Register** | `0x40022000` (`ACR=0x00`, `KEYR=0x08`, `SR=0x10`, `CR=0x14`, `ECCR=0x18`, `OPTR=0x20`) | `0x40023C00` (`ACR=0x00`, `KEYR=0x04`, `SR=0x0C`, `CR=0x10`, `OPTCR=0x14`) |
| **Unlock Keys** | `KEY1 = 0x45670123`, `KEY2 = 0xCDEF89AB` → `FLASH_KEYR` | `KEY1 = 0x45670123`, `KEY2 = 0xCDEF89AB` → `FLASH_KEYR` |
| **Voltage / Clock Req.** | Voltage Scaling Range 1 (`PWR_CR1.VOS=01b` — already configured in `boot_nucleo_g474re.S`); HSI16 auto-enabled | `HCLK >= 1 MHz`, `VDD = 2.7–3.6 V` for `x32` (`PSIZE=10b`) |
| **Cache Flush After Write** | Disable `ICEN`/`DCEN`, toggle `ICRST`/`DCRST`, re-enable `ICEN`/`DCEN` in `FLASH_ACR`, then `DSB`/`ISB` | Disable `ICEN`/`DCEN`, set then clear `ICRST`/`DCRST`, re-enable `ICEN`/`DCEN` in `FLASH_ACR`, then `DSB`/`ISB` |

### Key Takeaways from Hardware Inspection
1. **Kernel Size**: Both current pure-assembly firmware images are only **`0x257C` bytes (~9.4 KB)** (`0x08000000`–`0x0800257C`), fitting easily inside the first 16 KB.
2. **STM32G474 `DBANK` Runtime Detection**: Because `DBANK` (`FLASH_OPTR` bit 22) is an option byte that could be either `1` (2 KB pages, Bank 1 + Bank 2) or `0` (4 KB pages, Single Bank), the G474 assembly driver should read `FLASH_OPTR[22]` at runtime to compute `PNB` and `BKER` safely in either mode.
3. **STM32F407 Sector Erase Implication**: Erasing a 64 KB or 128 KB sector wipes the entire extended dictionary at once. Therefore, incremental re-saving ("add more RAM words to an existing Flash extended dictionary") requires buffering the existing Flash image + newly relocated RAM words in SRAM before erasing and reprogramming.

---

## 2. Proposed Flash Memory Layout

We can reserve an **identical virtual layout** on both MCUs, or use a clean board-defined symbol (`FLASH_DICT_BASE` / `FLASH_DICT_SIZE`):

| Option | `FLASH_DICT_BASE` | Size | STM32G474RE Mapping | STM32F407ZGT6 Mapping | Notes |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Option 1 (Recommended): Unified 64 KB at `0x08010000`** | `0x08010000` | **64 KB** (`0x08010000`–`0x0801FFFF`) | Bank 1: Pages 32–63 (2 KB, `DBANK=1`) or Pages 16–31 (4 KB, `DBANK=0`) | **Sector 4** (`SNB=4`, single 64 KB sector) | Fits comfortably in the ~112 KB RAM staging area during incremental erase+reprogram; leaves 64 KB (`0x08000000`–`0x0800FFFF`) for the kernel. |
| **Option 2: Unified 64 KB (or 128 KB) at `0x08040000`** | `0x08040000` | **64 KB** (or 128 KB) | **Bank 2, Page 0+** (enables hardware RWW when `DBANK=1`; zero chance of Bank 1 kernel overlap) | **Sector 6** (`SNB=6`, single 128 KB sector) | Best isolation on G474 (RWW across banks). On F407, Sector 6 is 128 KB (if image stays ≤ 64 KB, it still fits in RAM staging buffer). |

> **Recommendation**: **`0x08040000`** (64 KB usable cap so the entire Flash extended dictionary can always be staged in our ~112 KB RAM dictionary area during incremental erase+reprogram).
> - On **STM32G474RE**: starts at Bank 2 Page 0 (supports RWW if `DBANK=1`, and is page-aligned in both `DBANK=1` and `DBANK=0`).
> - On **STM32F407ZGT6**: starts at Sector 6 (`SNB=6`, 128 KB sector).
> - On **both MCUs**: `0x08040000` is only **256 KB** from the kernel at `0x08000000`, well inside the ARM Thumb-2 `BL` ±16 MB range — so relocated Flash words can **`BL docolon`/`docon`/`dovar` directly** without needing SRAM trampolines!

---

## 3. Metadata Header & Boot-Time Discovery

Place a small, 16-byte (two double-words, 8-byte aligned for G474 ECC) header at `FLASH_DICT_BASE`:

```text
Offset  Size  Field
0x00    4     MAGIC       = 0x464F5254  ("FORT") — erased Flash reads 0xFFFFFFFF
0x04    4     KERNEL_END  = ROM_LATEST  (address of last ROM word; invalidates stale Flash dict if kernel is reflashed!)
0x08    4     EXT_LATEST  = NFA of last word in Flash extended dictionary
0x0C    4     EXT_END     = 8-byte-aligned end address of Flash extended dictionary (next free Flash address)
0x10+   ...   Relocated Forth dictionary entries (identical header/CFA/PFA format to ROM)
```

### Boot Behavior (`forth_cold`)
1. Copy `uinit_data` to User Area (`0x20001040`), setting `DP = 0x20002000` and `LATEST = ROM_LATEST`.
2. Inspect `FLASH_DICT_BASE`:
   - If `MAGIC == 0x464F5254` **and** `KERNEL_END == ROM_LATEST`:
     - Override `LATEST` in the User Area with `EXT_LATEST`.
     - Optionally print `+ Flash Dict (N bytes)` on the `COLD` banner.
   - Otherwise (erased Flash, or kernel was rebuilt and `ROM_LATEST` changed):
     - Keep `LATEST = ROM_LATEST` (safe fallback — prevents crashes from stale ROM XT pointers after a kernel firmware update!).

---

## 4. RAM-to-Flash Relocation Mechanics

Because words compiled in RAM (`0x20002000`..`RAM_HERE`) contain RAM-specific pointers and PC-relative `BL` instructions to SRAM trampolines (`0x20001000`..`0x20001020`), simply copying raw bytes to Flash will not work. A structured **word-by-word relocator** is required:

### What Must Be Relocated (for each word in RAM, `[0x20002000 .. RAM_HERE)`):
Let `delta = FLASH_DEST - 0x20002000` (where `FLASH_DEST = EXT_END` if appending to an existing Flash dict, or `FLASH_DICT_BASE + 16` if starting fresh).

1. **Header Link Field (LFA)**:
   - If `0x20002000 <= LFA < RAM_HERE`, rewrite `LFA += delta`.
   - If `LFA` points into ROM or the previously saved Flash extended dictionary, leave unchanged.
2. **Code Field (CFA — 4-byte Thumb-2 `BL`)**:
   - Decode the RAM `BL` target (`0x20001000`..`0x20001020`) → map back to Flash action routine (`docolon`, `docon`, `dovar`, `douser`, `dodoes`).
   - Re-encode the 32-bit Thumb-2 `BL` instruction from the word's **new Flash CFA address** directly to the Flash action routine!
3. **Parameter Field (PFA)** — depends on the word's CFA action:
   - **`docolon` (colon definitions)**: Walk the threaded cell stream from `PFA` to the end of the word (the next word's LFA, or `RAM_HERE` for the last word):
     - If cell is `LIT_XT`: leave `LIT_XT` unchanged, **skip the next cell** (do not relocate numeric literals!).
     - If cell is `XSQUOTE` (`(S")`): leave unchanged, **skip the inline counted string** (aligned to 4 bytes).
     - If cell is `BRANCH`, `?BRANCH`, `XLOOP`, `XPLUSLOOP`: leave unchanged, **relocate the next cell** (branch target) by `+ delta` if in `[0x20002000 .. RAM_HERE)`.
     - Otherwise (normal XT): if `0x20002000 <= (cell & ~1) < RAM_HERE`, rewrite `cell += delta`.
   - **`docon` / `douser`**: Single literal cell — leave unchanged.
   - **`dovar` / `CREATE`**: See Section 5 below (Mutable Data Consideration).

### Incremental Save Flow (Multiple Saves)
To support calling `FLASH-SAVE` more than once:
1. Check `RAM_HERE > 0x20002000` (nothing to save if RAM dictionary is empty).
2. Calculate `existing_len` (0 if Flash header invalid, else `EXT_END - FLASH_DICT_BASE`).
3. Calculate `ram_len = ALIGN8(RAM_HERE - 0x20002000)`.
4. Check `existing_len + ram_len <= FLASH_DICT_MAX` (e.g., 64 KB) and verify staging buffer fits in free SRAM (`RAM_HERE .. 0x2001DFFC`).
5. **Stage in SRAM** (e.g., at a temporary buffer above `RAM_HERE`, or relocate in-place after copying existing Flash dict):
   - Copy existing Flash dictionary (`FLASH_DICT_BASE .. EXT_END`) to staging buffer (or build fresh 16-byte header if empty).
   - Append the relocated RAM dictionary (`0x20002000 .. RAM_HERE`), updating `EXT_LATEST` and `EXT_END` in the staged header.
6. **Erase & Program Flash** (with interrupts disabled via `CPSID I` / `CPSIE I`):
   - Call board-specific `flash_erase_dict` (erases only the needed 2 KB/4 KB pages on G474, or Sector 6 on F407).
   - Call board-specific `flash_program_buffer(FLASH_DICT_BASE, staging_buf, total_len)` (64-bit double-words on G474, 32-bit words on F407).
   - Flush Flash I-Cache & D-Cache (`FLASH_ACR`) + `DSB`/`ISB`.
7. **Reset RAM Dictionary**:
   - Update `LATEST = new EXT_LATEST` and `DP = 0x20002000`.
   - Verify or print summary (bytes written, free Flash remaining).

---

## 5. Design Considerations to Confirm Before Implementation

1. **`VARIABLE` / `CREATE ... ALLOT` in Flash**:
   - A `VARIABLE` compiled in RAM stores its mutable 4-byte value inside its PFA. If relocated verbatim to Flash, `123 MYVAR !` will fail (Flash is read-only).
   - **Options**:
     - **(a) Separate RAM Data Area (recommended for full Forth semantics)**: `VARIABLE` / `CREATE` (or a `RAM-VARIABLE` word) stores a pointer to a persistent RAM slot, or `FLASH-SAVE` warns/rejects mutable `VARIABLE`s.
     - **(b) Keep it simple for v1**: Document that Flash-saved words are immutable (colon definitions & `CONSTANT`s), and add a separate RAM variable allocator (`VDP`) in a follow-up if needed.
2. **Flash Region Address**:
   - **`0x08040000`** (Bank 2 Page 0 on G474 with RWW; Sector 6 on F407) vs **`0x08010000`** (Bank 1 Page 32/16 on G474; Sector 4 64 KB on F407).
3. **Forth Word Vocabulary**:
   - `FLASH-SAVE` (or `SAVE`): Relocates current RAM dictionary to Flash (appending to any existing Flash extended dictionary), resets `DP` to `0x20002000`, and updates `LATEST`.
   - `FLASH-RESET` (or `FLASH-FORGET` / `FACTORY`): Erases the Flash extended dictionary region and restores `LATEST` to `ROM_LATEST` and `DP` to `0x20002000` (restoring the original end of the dictionary).
   - `FLASH-INFO` (optional): Displays Flash dictionary base, used bytes, free bytes, and status.
4. **Board HAL Split**:
   - Keep `kernel/src/` 100% MCU-agnostic; implement only 2 tiny pure-assembly primitives in `boards/nucleo_g474re/src/boot_nucleo_g474re.S` and `boards/olimex_e407/src/boot_olimex_e407.S`:
     - `flash_erase_dict ( r0 = byte_len -- r0 = status )`
     - `flash_program_buf ( r0 = dst_flash, r1 = src_ram, r2 = byte_len -- r0 = status )`
   - Plus two constants exported per board: `FLASH_DICT_BASE`, `FLASH_DICT_SIZE`.
