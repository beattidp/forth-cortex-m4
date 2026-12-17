# Feature: ANS Forth 94 / Forth 2012 `STRING` & `STRING-EXT` Word Sets

## Overview
Implements **100% of `STRING` (8/8 Base)** and **100% of Forth 2012 `STRING-EXT` (3/3 Ext)** in pure ARM Thumb-2 assembly (`kernel/src/forth_string.inc`), controlled by `-D ENABLE_STRING` (default `1`).

## Architecture & Implementation
- **Base `STRING` Words (8/8)**:
  - Already in core: `/STRING`, `CMOVE`, `CMOVE>`.
  - Added in `forth_string.inc`:
    - `-TRAILING` (`docode`): strips trailing ASCII `0x20` spaces.
    - `BLANK` (`docolon`): `BL FILL`.
    - `COMPARE` (`docode`): unsigned byte lexicographical comparison returning `-1`, `0`, or `+1`.
    - `SEARCH` (`docode`): substring search returning `( c-addr3 u3 TRUE )` on match (including empty needle) or `( c-addr1 u1 FALSE )` on miss.
    - `SLITERAL` (`immed`): compiles `(S")` (`XSQUOTE`) + counted string + 4-byte alignment, so `FLASH-SAVE` relocates `SLITERAL` strings automatically.
- **Forth 2012 `STRING-EXT` Words (3/3)**:
  - `UNESCAPE` (`docode`): copies string doubling every `%` byte.
  - `REPLACES` (`docode`): registers or updates case-sensitive substitution macros in a static 768-byte `.bss` table (`str_sub_table`: 8 slots × 96 bytes — 30-byte name + 64-byte replacement).
  - `SUBSTITUTE` (`docode`): expands `%name%` macros into a destination buffer, handling `%%` escapes, unknown `%name%` literals, unterminated `%`, and buffer overflow (`n = -1`).
- **`ENVIRONMENT?`**: responds `TRUE TRUE` to `"STRING"` and `"STRING-EXT"` when `ENABLE_STRING=1`.

## Verification
- Built cleanly across all 3 boards (`nucleo_g474re`: 24,032 B Flash / 796 B RAM; `olimex_e407`: 31,868 B / 812 B; `olimex_p407`: 31,860 B / 812 B).
- Verified live on **Olimex STM32-P407** (`/dev/ttyUSB0`, `RS232_2`, J-Link Plus):
  - `tests/test_string.py`: **32/32 assertions passed** (including `UNESCAPE`, `REPLACES`, `SUBSTITUTE`, and `SLITERAL` + `FLASH-SAVE` + hardware reset persistence).
