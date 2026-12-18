# Feature: ANS Forth `MEMORY` (3/3) & Forth 2012 `XCHAR` / `XCHAR-EXT` (21/21)

## Overview
Implements **100% of `MEMORY` (3/3 Base)** in `kernel/src/forth_memory.inc` (`-D ENABLE_MEMORY=1`) and **100% of Forth 2012 `XCHAR` (10/10 Base) + `XCHAR-EXT` (11/11 Ext)** in `kernel/src/forth_xchar.inc` (`-D ENABLE_XCHAR=1`).

## `MEMORY` Architecture (`kernel/src/forth_memory.inc`)
- **Dedicated 16 KB SRAM Heap**: `0x20012000`–`0x20015FBF` (leaving 64 KB for the RAM dictionary `0x20002000`–`0x20011FFF`).
- **Block Format**: 8-byte 4-byte-aligned header (`size_flags` with bit 0 = allocated, `magic = 0x48454150` `"HEAP"`), terminated by a `0`-size sentinel at `0x20015FB8`. Lazy-initialized via `.bss` `heap_inited` flag so warm resets cleanly re-initialize the heap.
- **Words**:
  - `ALLOCATE ( u -- a-addr ior )`: first-fit with splitting (min 16-byte remainder), returns `ior = -59` on OOM.
  - `FREE ( a-addr -- ior )`: validates range, alignment, magic, and allocated bit (`ior = -60` on invalid/double-free), then coalesces all adjacent free blocks.
  - `RESIZE ( a-addr1 u -- a-addr2 ior )`: shrinks in-place (with splitting), expands in-place if next block is free, or relocates via `ALLOCATE` + byte copy + `FREE`; returns `( a-addr1 -61 )` on OOM without modifying the original block.
- **`ENVIRONMENT?`**: responds `TRUE TRUE` to `"MEMORY-ALLOC"`.

## `XCHAR` & `XCHAR-EXT` Architecture (`kernel/src/forth_xchar.inc`)
- **Encoding**: Full UTF-8 (1–4 bytes, Unicode `U+0000`–`U+10FFFF`).
- **Base `XCHAR` (10/10)**: `XC-SIZE`, `X-SIZE`, `XC!+`, `XC!+?`, `XC,`, `XC@+`, `XCHAR+`, `XEMIT`, `XKEY`, `XKEY?`.
- **`XCHAR-EXT` (11/11)**: `+X/STRING`, `-TRAILING-GARBAGE`, `EKEY>XCHAR`, `X-WIDTH`, `XC-WIDTH` (0 for control/combining, 2 for CJK/Hangul/Fullwidth/Emoji, 1 otherwise), `XCHAR-`, `XHOLD`, `X\STRING-`, plus `CHAR`, `[CHAR]`, and `PARSE` (added to `forth_m4_high.inc`, also advancing `CORE-EXT`).
- **`ENVIRONMENT?`**: responds `TRUE TRUE` to `"XCHAR"` and `"XCHAR-EXT"`.

## Verification
- Built cleanly across all 3 boards (`nucleo_g474re`: 31,160 B Flash / 800 B RAM; `olimex_e407`: 38,896 B / 816 B; `olimex_p407`: 38,888 B / 816 B).
- Verified live on **Olimex STM32-P407** (`/dev/ttyUSB0`, `RS232_2`, J-Link Plus):
  - `tests/test_memory_xchar.py`: **40/40 assertions passed** (heap alloc/free/double-free/coalesce/resize/OOM, 1/2/3/4-byte UTF-8 encode/decode, `XC!+?`, `XC,`, `+X/STRING`, `X\STRING-`, `-TRAILING-GARBAGE`, `XC-WIDTH`/`X-WIDTH`, `XHOLD`, `XEMIT`, `EKEY>XCHAR`, `PARSE`).
