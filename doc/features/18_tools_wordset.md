# Feature: ANS Forth 94 / Forth 2012 `TOOLS` & `TOOLS-EXT` (without `ASSEMBLER`)

## Overview
Implements **100% of `TOOLS` (5/5 Base)** and **18/22 (82%) of `TOOLS-EXT`** (every non-assembler/non-`EDITOR` word) in pure ARM Thumb-2 assembly and DTC colon definitions (`kernel/src/forth_tools.inc`), controlled by `-D ENABLE_TOOLS` (default `1`).

## Architecture & Implementation
- **Base `TOOLS` Words (5/5 = 100%)**:
  - Already in core: `?`, `WORDS`.
  - `.S`: non-destructively displays `<depth> item1 item2 ...` from bottom to top using `DEPTH` and `CS-PICK`.
  - `DUMP ( addr u -- )`: 16-bytes-per-line hex + ASCII memory dump preserving `BASE`.
  - `SEE ( "<spaces>name" -- )`: DTC decompiler powered by `DECODE-BL` (decodes 32-bit Thumb-2 `BL` instructions and follows the RAM trampoline table at `0x20001000..0x2000103F`) and `XT>NFA` (reverse-maps execution tokens across the active search order). Distinguishes `CODE`, `CONSTANT`, `VARIABLE`/`CREATE`, `USER`, `DOES>`, and colon (`: ... ;` + `IMMEDIATE`) definitions, formatting `LIT`, `(S")`, `(FLIT)`, `(LALLOC)`/`(L@)`/`(L!)`, and branch/loop targets inline.
- **`TOOLS-EXT` Words (18/22 = 82%, all non-assembler words)**:
  - Already in core: `BYE`, `STATE`.
  - Control-flow & return-stack: `AHEAD`, `CS-PICK`, `CS-ROLL`, `N>R`, `NR>`.
  - Dictionary & name-token introspection: `NAME>STRING`, `NAME>INTERPRET`, `NAME>COMPILE`, `TRAVERSE-WORDLIST`, `SYNONYM` (preserves immediacy and `FLASH-SAVE` relocatability), `FORGET` (guards ROM/Flash words).
  - Conditional compilation: `[DEFINED]`, `[UNDEFINED]`, `[IF]`, `[ELSE]`, `[THEN]` (supports arbitrary nesting and multi-line `REFILL` across console and blocks).
- **`REFILL` Unified**: Moved `REFILL` into `forth_m4_high.inc` so both `ENABLE_BLOCK=1` (E407/P407) and `ENABLE_BLOCK=0` (Nucleo-G474RE) builds have full `REFILL` support.
- **`ENVIRONMENT?`**: responds `TRUE TRUE` to `"TOOLS"` when `ENABLE_TOOLS=1`.

## Verification
- Built cleanly across all 3 boards (`nucleo_g474re`: 27,728 B Flash / 796 B RAM; `olimex_e407`: 35,464 B / 812 B; `olimex_p407`: 35,456 B / 812 B).
- Verified live on **Olimex STM32-P407** (`/dev/ttyUSB0`, `RS232_2`, J-Link Plus):
  - `tests/test_tools.py`: **31/31 assertions passed** (including `SEE` across all word kinds, `DUMP`, `.S`, `TRAVERSE-WORDLIST`, nested `[IF]/[ELSE]/[THEN]`, `FORGET`, `N>R`/`NR>`, and `SYNONYM` persisting across `FLASH-SAVE` + J-Link reset).
