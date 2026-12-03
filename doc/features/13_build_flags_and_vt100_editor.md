# Feature 13 (Phase C): Build-Time Word-Set Flags, `FACILITY` Base 100%, & VT100 Block Editor

- **Date**: 2026-12-03
- **Target Verification**: Olimex STM32-E407 (`25,164 B` Flash, all features enabled); ST Nucleo-G474RE (`17,324 B` Flash, `ENABLE_SD=0`, `ENABLE_BLOCK=0`, `ENABLE_EDITOR=0`)

---

## 1. Build-Time Conditional Word-Set Flags
Switched `kernel/src/forth_kernel.S` to C-preprocessor `#include` across `forth_m4_prim.inc`, `forth_m4_d.inc`, and `forth_m4_high.inc`, enabling per-board feature selection via `-D` flags in `platformio.ini`:
- `ENABLE_FLASH_DICT` (default `1`)
- `ENABLE_LOCALS` (default `1`)
- `ENABLE_SD` (`1` on E407, `0` on Nucleo-G474RE)
- `ENABLE_BLOCK` (default `ENABLE_SD`; when `0`, `FLASH-SAVE` reclaims the full 84 KB staging area up to `0x20017000`)
- `ENABLE_EDITOR` (default `ENABLE_BLOCK`)

Because every `head`/`immed` macro chains via `.set link, 98b`, omitted word sets splice cleanly out of the ROM dictionary with zero dead code, and `ENVIRONMENT?` accurately reflects only the compiled-in word sets.

---

## 2. `FACILITY` Base 100% (`AT-XY`, `KEY?`, `PAGE`)
- Fixed `AT-XY ( col row -- )` in `kernel/src/forth_m4_high.inc` to emit standard 1-based, space-free VT100 CSI (`ESC [ row+1 ; col+1 H`) using `.N`.
- Added `PAGE ( -- )` (`ESC [ 2 J ESC [ H`) and `"FACILITY"` → `TRUE TRUE` in `ENVIRONMENT?`.

---

## 3. VT100 16×64 Full-Screen Block Editor (`kernel/src/forth_editor.inc`)
- **`WIPE ( -- )`**: fills current `SCR @` block with spaces and marks `UPDATE`.
- **`EDIT ( u -- )`**: full-screen 16×64 interactive editor over VT100 serial (`AT-XY`, `PAGE`, `KEY`, `BLOCK`, `UPDATE`, `SAVE-BUFFERS`):
  - Arrow keys (`ESC[A/B/C/D`), printable ASCII overwrite with instant in-place echo, `Backspace`, `Enter`, `Ctrl-S` (`SAVE-BUFFERS` + `"Saved!"`), `Ctrl-W` (`WIPE`), `Ctrl-N`/`Ctrl-P` (next/prev block), `Ctrl-L` (redraw), `Ctrl-Q` (exit cleanly to REPL).

---

## 4. Verification
- `pio run -e nucleo_g474re -e olimex_e407`: **SUCCESS** (`17,324 B` G474 / `25,164 B` E407).
- `python3 tests/test_editor.py --port /dev/ttyUSB0` on Olimex STM32-E407: **ALL PASS** (verified `ENVIRONMENT? FACILITY`, `AT-XY`, `PAGE`, interactive `20 EDIT` with `Ctrl-W`, arrow keys, `Backspace`, `Ctrl-S`, `Ctrl-Q`, and `EMPTY-BUFFERS 20 LOAD` executing edited Forth definitions from microSD).
