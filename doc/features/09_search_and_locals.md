# Feature 09: Forth 2012 `SEARCH` and `LOCALS` Word Sets

- **Date**: 2026-12-02
- **Target Verification**: Olimex STM32-E407 (`STM32F407ZGT6`), also builds cleanly for ST Nucleo-G474RE (`STM32G474RET6`)
- **Firmware Size**: 15,648 bytes (`olimex_e407`) / 15,720 bytes (`nucleo_g474re`)

---

## 1. Overview
Implemented the full **ANS Forth 94 / Forth 2012 Search-Order (`SEARCH` + `SEARCH-EXT`)** and **Locals (`LOCALS` + `LOCALS-EXT` + `TO`)** word sets directly in the Cortex-M4 DTC kernel, with full `FLASH-SAVE` relocation support for colon definitions using locals.

---

## 2. `SEARCH` + `SEARCH-EXT` Architecture
- **Wordlist IDs (`wid`)**: A `wid` is the 32-bit cell address holding the head NFA of a wordlist chain (`0` = empty).
- **`FORTH-WORDLIST`** returns `UP + 28` (the existing `LATEST` user cell), keeping 100% compatibility with ROM startup and `FLASH-SAVE`.
- **User Area Extensions (`UP = 0x20001040`)**:
  - `CURRENT` (`+44`): active compilation wordlist `wid`.
  - `ORDER#` (`+48`): active search-order depth (`0..16`).
  - `LASTNFA` (`+52`): NFA of most recently created definition (used by `HIDE`, `REVEAL`, `IMMEDIATE`, `(DOES>)`, `RECURSE`, `CONSTANT`, `USER`).
  - `CONTEXT[0..15]` (`+64..+124`): 16-deep search-order stack (`CONTEXT[ORDER#-1]` searched first).
- **Implemented Words**:
  - Base: `FORTH-WORDLIST`, `WORDLIST`, `GET-CURRENT`, `SET-CURRENT`, `DEFINITIONS`, `GET-ORDER`, `SET-ORDER`, `SEARCH-WORDLIST`, `FIND`.
  - Ext: `ALSO`, `FORTH`, `ONLY`, `ORDER`, `PREVIOUS`, plus helper `VOCABULARY` (compiled as a standard `docolon` word calling `(SET-TOP)`) and `WORDS` updated to display the top wordlist.

---

## 3. `LOCALS` + `LOCALS-EXT` + `TO` Architecture
- **Dedicated SRAM Regions**:
  - `0x20000800`–`0x20000BFF` (1 KB): compile-time local name table (16 entries × 32 B; byte `0` = length, bytes `1..30` = name, byte `31` = 1-based runtime slot index).
  - `0x20000C00`–`0x20000FFF` (1 KB): dedicated runtime locals stack (`LOCSP` at `UP+56`, growing downward from `0x20001000`).
- **Thumb-2 Primitives (`kernel/src/forth_m4_prim.inc`)**:
  - `(LALLOC)`: unpacks inline `(n_init << 16) | n_total`, saves previous `LOCSP`, pops `n_init` stack items into slots `n_init..1` (rightmost = TOS), zero-fills slots `n_init+1..n_total`, and pushes `lfree_trampoline` onto `RSP`.
  - `(LFREE)`: restores previous `LOCSP` from `[LOCSP]` (invoked automatically by `lfree_trampoline` on any `EXIT` or `;`).
  - `(L@)` / `(L!)`: fast 5-instruction fetch/store at `[LOCSP + inline_offset]`.
- **High-Level Words (`kernel/src/forth_m4_high.inc`)**:
  - `(LOCAL)` (ANS 94 base, assigns reverse slot indices `n..1` on `u = 0` finalization).
  - `LOCALS|` (ANS 94 `LOCALS-EXT`).
  - `{:` (Forth 2012 `LOCALS-EXT` supporting `{: a b | c -- d :}`).
  - `TO` (compiles `(L!)` + offset for active locals).
  - `INTERPRET` checks `LOCAL-FIND` before `FIND` when `STATE @` and `LOCAL# @` are non-zero; `;` and `DOES>` clear `LOCAL#`; `QUIT` (and `ABORT`) resets `LOCAL# = 0` and `LOCSP = 0x20001000`.
- **`FLASH-SAVE` Integration (`kernel/src/forth_flash.inc`)**:
  - `.Lcolon_loop` skips the 1 raw inline parameter cell after `(LALLOC)`, `(L@)`, and `(L!)`, enabling flashed words with locals to survive hardware resets.

---

## 4. Verification
- Built both `olimex_e407` and `nucleo_g474re` via `pio run -e olimex_e407 -e nucleo_g474re` (0 warnings, 0 errors).
- Flashed **Olimex STM32-E407** via J-Link and passed:
  - `tests/test_search_locals.py --port /dev/ttyUSB0 --board e407` (**47/47 checks passed**, including `FLASH-SAVE` + J-Link reset of a `{: ... :}` + `TO` word).
  - `tests/test_flash_dict.py --port /dev/ttyUSB0 --board e407` (**100% pass**, zero regressions).
