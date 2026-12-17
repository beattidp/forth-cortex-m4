# Worklog: 2026-12-17 — Milestone 2: 100% `DOUBLE` & `DOUBLE-EXT` Word Sets

- **Date / Time**: 2026-12-17 14:40 MST
- **Agent**: Antigravity
- **User**: beattidp

## Summary of Actions
1. **Implemented `kernel/src/forth_double.inc`** with build flag `-D ENABLE_DOUBLE` (default `1`) in `kernel/src/forth_kernel.S`:
   - Thumb-2 primitives: `D2*`, `D2/`, `DU<`, `2ROT`.
   - High-level words: `2LITERAL`, `2CONSTANT`, `2VARIABLE`, `2VALUE`, `D>S`, `D0<`, `D0=`, `D=`, `DABS`, `DMAX`, `DMIN`, `D.R`, `D.`, `?DNUMBER`.
2. **Integrated into `kernel/src/forth_m4_high.inc`**:
   - Added `?DNUMBER` → `2LITERAL` hook in `INTERPRET` (trailing-`.` 64-bit integer literals).
   - Extended `TO` to support `2VALUE` in both interpret and compile modes.
   - Added `"DOUBLE"` and `"DOUBLE-EXT"` queries to `ENVIRONMENT?`.
   - Replaced the stub `M*/` with a full 96-bit intermediate Thumb-2 `M*/` (`umull` + `umlal` + 64-bit restoring division).
   - Fixed a latent stack-underflow bug in `SPACES` when `n <= 0` (`QBRANCH 3f` skips the post-loop `DROP`).
3. **Created & ran live hardware test suite `tests/test_double.py`** on **Olimex STM32-P407** (`/dev/ttyUSB0`, `RS232_2`, J-Link Plus):
   - All 31 `DOUBLE` & `DOUBLE-EXT` assertions passed, including 96-bit `M*/`, `2VALUE`+`TO`, and `FLASH-SAVE` + J-Link hardware reset persistence.
   - Re-ran `tests/test_float.py` (39/39 passed, zero regressions).
4. **Updated documentation**:
   - `README.md`, `doc/specification.md`, `doc/user-manual.md`, `doc/features/16_double_wordset.md`.
