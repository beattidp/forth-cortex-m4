# Worklog: Release v2.4-sdio-block, Build-Time Flags, & Phase C VT100 Block Editor

- **Date**: 2026-12-03
- **Time**: 16:10 MST
- **Agent**: Antigravity Assistant
- **User**: beattidp
- **Branch**: `main`

---

## 1. Objective
1. Tag and push `v2.4-sdio-block` to `origin`.
2. Add build-time conditional word-set flags (`ENABLE_FLASH_DICT`, `ENABLE_LOCALS`, `ENABLE_SD`, `ENABLE_BLOCK`, `ENABLE_EDITOR`) so boards without SD hardware (e.g. Nucleo-G474RE) omit SD/BLOCK/EDITOR cleanly.
3. Implement Phase C: `FACILITY` base 100% (`AT-XY` 1-based CSI fix, `PAGE`, `ENVIRONMENT? FACILITY`) and the VT100 16×64 full-screen block editor (`EDIT`, `WIPE`), verified live on Olimex STM32-E407.

---

## 2. Changes Made
- **Release**: Tagged `v2.4-sdio-block` on `e872531` and pushed `main` + tag to `origin`.
- **Build Flags (`1e55f8f`)**: Converted `.include` to `#include` in `forth_kernel.S`; guarded `FLASH_DICT`, `LOCALS`, `SD`, `BLOCK`, and `EDITOR` across `forth_m4_prim.inc`, `forth_m4_high.inc`, `forth_flash.inc`, and `platformio.ini` (reducing `nucleo_g474re` from 21.9 KB → 17.3 KB).
- **Phase C**:
  - `kernel/src/forth_m4_high.inc`: Added `.N`, fixed `AT-XY` to emit 1-based space-free ANSI CSI, added `PAGE`, `"FACILITY"` in `ENVIRONMENT?`, `ED-ROW`/`ED-COL` user slots, and `#if ENABLE_EDITOR` include.
  - `kernel/src/forth_editor.inc`: Implemented `WIPE` and `EDIT` (16×64 VT100 full-screen editor with arrow keys, `Backspace`, `Enter`, `Ctrl-S`/`W`/`N`/`P`/`L`/`Q`).
  - `tests/test_editor.py`: Added live interactive hardware test suite.
  - Updated `doc/specification.md`, `doc/user-manual.md`, and created `doc/features/13_build_flags_and_vt100_editor.md`.

---

## 3. Verification Results
- `pio run -e nucleo_g474re -e olimex_e407`: **SUCCESS** (`17,324 B` G474 / `25,164 B` E407).
- `python3 tests/test_editor.py --port /dev/ttyUSB0`: **ALL PASS**.
