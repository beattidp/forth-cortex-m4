# Worklog: Implementation & Hardware Verification of SEARCH + LOCALS

- **Date**: 2026-12-02
- **Time**: 19:10 MST
- **Agent**: Antigravity Assistant
- **User**: beattidp
- **Branch**: `main`

---

## 1. Objective
Implement the approved Forth 2012 **`SEARCH`** and **`LOCALS`** design plan across the ARM Cortex-M4 Forth kernel and verify live on the **Olimex STM32-E407** hardware target.

---

## 2. Changes Made
- **`kernel/src/forth_kernel.S`**: Extended `uinit_data` slots `11..15` with `CURRENT`, `ORDER#`, `LASTNFA`, `LOCSP`, and `LOCAL#`.
- **`kernel/src/forth_m4_prim.inc`**:
  - Initialized `CONTEXT[0..15]` in `forth_cold` and synced `LASTNFA` on Flash Extended Dictionary discovery.
  - Added 4 Thumb-2 locals runtime primitives: `(LALLOC)` (with automatic `lfree_trampoline` pushed to `RSP`), `(LFREE)`, `(L@)`, and `(L!)`.
- **`kernel/src/forth_m4_high.inc`**:
  - Implemented `SEARCH` + `SEARCH-EXT` (`FORTH-WORDLIST`, `WORDLIST`, `GET-CURRENT`, `SET-CURRENT`, `DEFINITIONS`, `GET-ORDER`, `SET-ORDER`, `SEARCH-WORDLIST`, refactored `FIND`, `ALSO`, `FORTH`, `ONLY`, `ORDER`, `PREVIOUS`, `VOCABULARY`, updated `WORDS`).
  - Refactored `CREATE`, `HIDE`, `REVEAL`, `IMMEDIATE`, `(DOES>)`, `RECURSE`, `CONSTANT`, and `USER` to use `CURRENT` and `LASTNFA`.
  - Implemented `LOCALS` + `LOCALS-EXT` + `TO` (`LOCAL-FIND`, `(ADD-LOCAL)`, `(EMIT-LALLOC)`, `(LOCAL)`, `LOCALS|`, `{:`, `TO`), `INTERPRET` local-lookup hook, and `;`/`DOES>`/`QUIT` cleanup.
- **`kernel/src/forth_flash.inc`**: Added inline-cell skip for `(LALLOC)`, `(L@)`, `(L!)` in `.Lcolon_loop`, and synced `LASTNFA`/search-order state in `FLASH-SAVE` and `(FLASH-RESET)`.
- **`tests/test_search_locals.py`**: Added 47-check automated hardware test suite covering all `SEARCH`, `LOCALS`, `TO`, `DO`/`LOOP`+`>R`, early `EXIT`, recursion, and `FLASH-SAVE` + J-Link hardware reset persistence.
- **Docs**: Updated `doc/specification.md`, `doc/user-manual.md`, and created `doc/features/09_search_and_locals.md`.

---

## 3. Verification Results
- `pio run -e olimex_e407 -e nucleo_g474re`: **SUCCESS** (`15,648 B` E407 / `15,720 B` G474).
- `python3 tests/test_search_locals.py --port /dev/ttyUSB0 --board e407`: **47/47 PASS**.
- `python3 tests/test_flash_dict.py --port /dev/ttyUSB0 --board e407`: **ALL PASS** (zero regressions).
