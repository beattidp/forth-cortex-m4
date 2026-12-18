# Feature: 100% Forth 2012 `CORE-EXT` (49/49) + Prefixes & `FACILITY-EXT` (37/37)

## Overview
Completes **100% of Forth 2012 `CORE-EXT` (49/49)** (`kernel/src/forth_core_ext.inc` + `?NUMBER`/`TO` hooks) and **100% of Forth 2012 `FACILITY-EXT` (37/37)** (`kernel/src/forth_facility_ext.inc`, `-D ENABLE_FACILITY_EXT=1`), bringing the kernel to **538 ROM words** with **13/13 Base** and **11/13 Extension** word sets at 100%.

## `CORE-EXT` & Numeric Prefixes (`kernel/src/forth_core_ext.inc`)
- **Forth 2012 Prefixes in `?NUMBER`**: `#dec`, `$hex`, `%bin` (with optional sign, preserving `BASE`), and `'c'` character literals.
- **Added 26 remaining `CORE-EXT` words**:
  - Primitives: `2>R`, `2R>`, `2R@`, `ROLL`.
  - Comparisons, formatting & strings: `0<>`, `<>`, `.R`, `U.R`, `ERASE`, `UNUSED`, `HOLDS`, `PARSE-NAME`, `C"` (relocatable via `XSQUOTE`).
  - Defining & control flow: `BUFFER:`, `:NONAME` (emits fresh `BL docolon` via `,CF`), `?DO`, `VALUE` (integrated with `TO` in interpret & compile modes), `DEFER`, `DEFER@`, `DEFER!`, `IS`, `ACTION-OF`, `MARKER`, `SAVE-INPUT`, `RESTORE-INPUT`, `[COMPILE]`.
- **`ENVIRONMENT?`**: responds `TRUE TRUE` to `"CORE-EXT"`.

## `FACILITY-EXT` (`kernel/src/forth_facility_ext.inc`)
- **Structures (5)**: `BEGIN-STRUCTURE`, `END-STRUCTURE`, `+FIELD`, `FIELD:`, `CFIELD:` (zero-overhead offset-0 fields, `FLASH-SAVE` compatible).
- **Timing & Output (3)**: `EMIT?`, `MS` (accurate Cortex-M4 `DWT->CYCCNT` millisecond delay for 168/170 MHz), `TIME&DATE` (DWT-backed uptime clock from `2026-01-01`).
- **Extended Keyboard (29)**: `EKEY?`, `EKEY` (decodes VT100 CSI sequences using a non-overrunning `KEY?` poll loop), `EKEY>CHAR`, `EKEY>FKEY`, and all 25 Forth 2012 `K-*` key & modifier constants (`K-UP`..`K-F12`, `K-SHIFT-MASK`, `K-CTRL-MASK`, `K-ALT-MASK`).
- **`ENVIRONMENT?`**: responds `TRUE TRUE` to `"FACILITY-EXT"`.

## Verification
- Built cleanly across all 3 boards (`nucleo_g474re`: 35,372 B Flash / 816 B RAM; `olimex_e407`: 49,212 B / 836 B; `olimex_p407`: 49,196 B / 836 B).
- Verified live on **Olimex STM32-E407** (`/dev/ttyUSB1`):
  - `tests/test_core_ext.py`: **23/23 assertions passed**.
  - `tests/test_facility_ext.py`: **14/14 assertions passed** (including live VT100 `ESC[A` → `K-UP` decoding, accurate `200 MS`, and `TIME&DATE` progression).
