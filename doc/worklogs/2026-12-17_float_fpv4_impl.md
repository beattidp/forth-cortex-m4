# Worklog: Hardware FPv4-SP FLOAT Word Set (Phase 1 Implementation)

- **Date**: 2026-12-17
- **Time**: 12:47 MST
- **Agent**: Antigravity Assistant
- **User**: beattidp
- **Branch**: `main`

---

## 1. Objective
Implement Phase 1 of the hardware `FPv4-SP` `FLOAT` word set (100% `FLOAT` base 31/31 + 17 core `FLOAT-EXT` words), integrate with `INTERPRET`, `CATCH`/`THROW`, `ENVIRONMENT?`, and `FLASH-SAVE`, and verify builds across all 3 STM32 boards.

---

## 2. Changes Made
- **`kernel/src/forth_kernel.S`**: Enabled `.fpu fpv4-sp-d16` and `-D ENABLE_FLOAT` (default `1`).
- **`kernel/src/forth_m4_prim.inc`**: Initialized `FSP = 0x20000800` (`UP+168`) and `FPREC = 7` (`UP+172`) in `forth_cold`.
- **`kernel/src/forth_m4_high.inc`**: Added `FSP`/`FPREC` user vars, `INTERPRET` float-literal hook (`E`/`e` in `BASE 10`), `QUIT` `FSP` reset, `CATCH`/`THROW` `FSP` save/restore, `ENVIRONMENT?` (`FLOATING`, `FLOATING-STACK`), and `#include "forth_float.inc"`.
- **`kernel/src/forth_flash.inc`**: Added `(FLIT)` inline-cell skip in `.Lcolon_loop` for `FLASH-SAVE` compatibility.
- **`kernel/src/forth_float.inc`**: Implemented all 31 `FLOAT` base words + 17 `FLOAT-EXT` words (`FABS`, `FSQRT`, `FTRUNC`, `F~`, `S>F`, `F>S`, `PRECISION`, `SET-PRECISION`, `F.`, `FS.`, `FE.`, `SF@`/`SF!`/`SFALIGN`/`SFALIGNED`/`SFLOAT+`/`SFLOATS`).
- **`tests/test_float.py`**: Added automated hardware test suite covering all `FLOAT` ops, `>FLOAT`/`REPRESENT`/`F.`/`FS.`/`FE.`, `CATCH`/`THROW` unwind, and `FLASH-SAVE` + reset.
- **Docs**: Updated `README.md`, `doc/specification.md`, `doc/user-manual.md`, and created `doc/features/15_float_fpv4.md`.

---

## 3. Verification Results
- `pio run` (`nucleo_g474re`, `olimex_e407`, `olimex_p407`): **3/3 SUCCESS** (`21,720 B` / `29,556 B` / `29,600 B`).
- Mechanical audit: **31/31 `FLOAT` base (100%)**, **17/48 `FLOAT-EXT`**, **369 total ROM words**.
- **Live Hardware Verification (Olimex STM32-P407, J-Link Plus, `RS232_2` on `/dev/ttyUSB0`)**:
  - Added `-D P407_CONSOLE_RS232_2=1` option in `boards/olimex_p407/src/boot_olimex_p407.S` (`USART3` `PD8`/`PD9` AF7 @ 42 MHz APB1) alongside `RS232_1` (`USART6`).
  - `python3 tests/test_float.py --board p407 --port /dev/ttyUSB0`: **39/39 PASS** (including `FLASH-SAVE` + J-Link hardware reset of `FLITERAL`s).
