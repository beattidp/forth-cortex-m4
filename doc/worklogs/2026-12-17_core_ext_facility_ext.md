# Worklog: 2026-12-17 — Milestone 7: 100% `CORE-EXT` (49/49) + Prefixes & `FACILITY-EXT` (37/37)

- **Date / Time**: 2026-12-17 19:50 MST
- **Agent**: Antigravity
- **User**: beattidp

## Summary of Actions
1. **Tagged and pushed `v3.0-file-fat32`** to `origin/main`.
2. **Implemented `kernel/src/forth_core_ext.inc`** + `?NUMBER` & `TO` updates in `forth_m4_high.inc`:
   - Added all 26 remaining `CORE-EXT` words (**49/49 = 100%**) and Forth 2012 `#`/`$`/`%`/`'c'` literal prefixes.
   - Added `"CORE-EXT"` to `ENVIRONMENT?`.
3. **Implemented `kernel/src/forth_facility_ext.inc`** (`-D ENABLE_FACILITY_EXT=1`):
   - Added all 37 `FACILITY-EXT` words (**37/37 = 100%**): structures, DWT `MS` & `TIME&DATE`, `EMIT?`, VT100 `EKEY`/`EKEY?`/`EKEY>CHAR`/`EKEY>FKEY`, and all 25 `K-*` constants.
   - Added `"FACILITY-EXT"` to `ENVIRONMENT?`.
4. **Verified live on Olimex STM32-E407** (`/dev/ttyUSB1`):
   - `tests/test_core_ext.py`: **23/23 passed**.
   - `tests/test_facility_ext.py`: **14/14 passed** (including live VT100 `ESC[A` → `K-UP` decoding).
5. **Updated documentation**: `README.md`, `doc/specification.md`, `doc/user-manual.md`, `doc/features/22_core_ext_facility_ext.md`.
6. **Added SwiftForth-style `GILD` / `EMPTY`** RAM checkpointing (`kernel/src/forth_core_ext.inc` + `FLASH-SAVE` sync in `forth_flash.inc`), verified live on STM32-E407 (**26/26** passed in `tests/test_core_ext.py`), and documented all custom/platform/non-standard commands with reference tables and examples in `doc/specification.md` (Section 7) and `doc/user-manual.md` (Section 6d).
