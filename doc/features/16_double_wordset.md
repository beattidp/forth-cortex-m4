# Feature: ANS Forth 94 / Forth 2012 `DOUBLE` & `DOUBLE-EXT` Word Sets

## Overview
Implements **100% of `DOUBLE` (20/20 Base)** and **100% of `DOUBLE-EXT` (3/3 Ext)** in pure ARM Thumb-2 assembly and DTC colon definitions (`kernel/src/forth_double.inc`), controlled by the build-time flag `-D ENABLE_DOUBLE` (default `1`).

## Architecture & Implementation
- **Stack Representation**: 64-bit double-cell integers are represented as `( d_lo d_hi )` with `d_hi` in `tos` (`r0`) and `d_lo` at `[psp]`.
- **Thumb-2 Primitives**:
  - `D2*` (`adds` + `adc`) — 64-bit left shift by 1 bit.
  - `D2/` (`asrs` + `rrx`) — signed 64-bit arithmetic right shift by 1 bit.
  - `DU<` (`subs` + `sbcs`) — unsigned 64-bit less-than comparison.
  - `2ROT` — 6-cell stack rotation `( x1 x2 x3 x4 x5 x6 -- x3 x4 x5 x6 x1 x2 )`.
  - `M*/` (in `forth_m4_high.inc`) — full **96-bit intermediate** (`umull` + `umlal` + 64-bit restoring shift-subtract division) signed scaling `( d1 n1 +n2 -- d2 )`.
- **High-Level Words (`kernel/src/forth_double.inc`)**:
  - Defining & literals: `2LITERAL`, `2CONSTANT`, `2VARIABLE`, `2VALUE`, `?DNUMBER`.
  - Comparisons & arithmetic: `D>S`, `D0<`, `D0=`, `D=`, `DABS`, `DMAX`, `DMIN`.
  - Formatted output: `D.R`, `D.`.
- **Interpreter & `TO` Integration (`kernel/src/forth_m4_high.inc`)**:
  - `INTERPRET` invokes `?DNUMBER` (before `FLOAT-LIT?`) to parse signed 64-bit integer literals terminated with `.` (e.g., `100000000000.`, `-100000000000.`), compiling via `2LITERAL` in compile state.
  - `TO` detects `2VALUE` targets (body containing `TWOFETCH`) and stores via `2!` in both interpret and compile states.
  - `ENVIRONMENT?` responds `TRUE TRUE` to `"DOUBLE"` and `"DOUBLE-EXT"` when `ENABLE_DOUBLE=1`.
- **Bug Fix (`SPACES`)**: Fixed a latent stack-underflow bug in `SPACES` (`forth_m4_high.inc`) where `n <= 0` executed an extra `DROP`, corrupting callers such as `0 D.R` (`D.`).

## Verification
- Built cleanly across all 3 boards (`nucleo_g474re`: 23,096 B Flash; `olimex_e407`: 30,932 B Flash; `olimex_p407`: 30,924 B Flash).
- Verified live on **Olimex STM32-P407** (`/dev/ttyUSB0`, `RS232_2`, J-Link Plus):
  - `tests/test_double.py`: **31/31 assertions passed** (including 96-bit `M*/`, `2VALUE`+`TO`, `2LITERAL`, and `FLASH-SAVE` + hardware reset persistence).
  - `tests/test_float.py`: **39/39 assertions passed** (zero regression in `INTERPRET` or `FLOAT`).
