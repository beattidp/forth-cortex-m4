# Feature 15: Hardware `FPv4-SP` `FLOAT` (100% Base) & Core `FLOAT-EXT` Word Sets

- **Date**: 2026-12-17
- **Build Flag**: `-D ENABLE_FLOAT=1` (default `1` on all 3 boards)
- **Firmware Sizes**: `21,720 B` (`nucleo_g474re`) / `29,556 B` (`olimex_e407`) / `29,600 B` (`olimex_p407`) — **369 ROM words** on full E407/P407 builds

---

## 1. Standards Coverage Achieved
- **`FLOAT` Base**: **31 / 31 (100.0%)** — `>FLOAT`, `D>F`, `F!`, `F*`, `F+`, `F-`, `F/`, `F0<`, `F0=`, `F<`, `F>D`, `F@`, `FALIGN`, `FALIGNED`, `FCONSTANT`, `FDEPTH`, `FDROP`, `FDUP`, `FLITERAL`, `FLOAT+`, `FLOATS`, `FLOOR`, `FMAX`, `FMIN`, `FNEGATE`, `FOVER`, `FROT`, `FROUND`, `FSWAP`, `FVARIABLE`, `REPRESENT`
- **`FLOAT-EXT` (Core Phase 1)**: **17 / 48 (35%)** — `FABS`, `FSQRT`, `FTRUNC`, `F~`, `S>F`, `F>S`, `PRECISION`, `SET-PRECISION`, `F.`, `FS.`, `FE.`, `SF@`, `SF!`, `SFALIGN`, `SFALIGNED`, `SFLOAT+`, `SFLOATS`

---

## 2. Architecture (`kernel/src/forth_float.inc`)
- **Hardware FPU**: Uses `.fpu fpv4-sp-d16` directly on the Cortex-M4F `FPv4-SP` unit (`vadd.f32`, `vsub.f32`, `vmul.f32`, `vdiv.f32`, `vsqrt.f32`, `vabs.f32`, `vneg.f32`, `vcmp.f32`, `vcvt.*`, `vcvtr.*`).
- **Dedicated 1 KB FP Stack**: `0x20000400`–`0x200007FF` (256 IEEE-754 `binary32` floats, top `0x20000800`), pointer `FSP` in User Area `+168`, `FPREC` in `+172` (default `7`).
- **Kernel Integration**:
  - `INTERPRET` parses floating-point literals containing `E`/`e` when `BASE = 10` (via `FLOAT-LIT?` → `>FLOAT` → `FLITERAL`).
  - `CATCH`/`THROW` saves/restores `FSP`; `QUIT` resets `FSP = 0x20000800`.
  - `FLASH-SAVE` (`forth_flash.inc`) skips the inline 32-bit IEEE-754 cell after `(FLIT)` so words with `FLITERAL`s and `FCONSTANT`s survive hardware reset.
  - `ENVIRONMENT?` reports `"FLOATING"` → `TRUE` and `"FLOATING-STACK"` → `256`.

---

## 3. Verification
- `pio run` (all 3 boards: `nucleo_g474re`, `olimex_e407`, `olimex_p407`): **3/3 SUCCESS**, 0 warnings, 0 errors.
- Mechanical coverage check: **31/31 `FLOAT` base (100%)**, **17/48 `FLOAT-EXT`**.
- **Live Hardware Verification on Olimex STM32-P407** (`RS232_2` `USART3` on `/dev/ttyUSB0`, J-Link Plus):
  - `python3 tests/test_float.py --board p407 --port /dev/ttyUSB0`: **39/39 PASS** (including `F.`, `FS.`, `FE.`, `CATCH`/`THROW` FP stack unwind, and `FLASH-SAVE` + J-Link hardware reset persistence of `: C>F 1.8E0 F* 32.0E0 F+ ;`).
