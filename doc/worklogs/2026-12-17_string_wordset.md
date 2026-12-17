# Worklog: 2026-12-17 — Milestone 3: 100% `STRING` & `STRING-EXT` Word Sets

- **Date / Time**: 2026-12-17 14:46 MST
- **Agent**: Antigravity
- **User**: beattidp

## Summary of Actions
1. **Tagged and pushed `v2.7-double`** to `origin/main`.
2. **Implemented `kernel/src/forth_string.inc`** with build flag `-D ENABLE_STRING` (default `1`) in `kernel/src/forth_kernel.S`:
   - `STRING` base: `-TRAILING`, `BLANK`, `COMPARE`, `SEARCH`, `SLITERAL` (joining `/STRING`, `CMOVE`, `CMOVE>` for **8/8 = 100%**).
   - `STRING-EXT` (Forth 2012): `UNESCAPE`, `REPLACES`, `SUBSTITUTE` (**3/3 = 100%**) backed by a 768-byte static `.bss` substitution table (`8 × 96 B`).
   - Added `"STRING"` and `"STRING-EXT"` queries to `ENVIRONMENT?`.
3. **Created & ran live hardware test suite `tests/test_string.py`** on **Olimex STM32-P407** (`/dev/ttyUSB0`, `RS232_2`, J-Link Plus):
   - All 32 assertions passed, including `UNESCAPE`, `REPLACES`, `SUBSTITUTE` (escapes, unknown macros, updates, overflow), and `SLITERAL` surviving `FLASH-SAVE` + J-Link hardware reset.
4. **Updated documentation**:
   - `README.md`, `doc/specification.md`, `doc/user-manual.md`, `doc/features/17_string_wordset.md`.
