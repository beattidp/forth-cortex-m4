# Design Plan: Hardware `FPv4-SP` `FLOAT` Word Set (ANS Forth 94 / Forth 2012)

- **Date**: 2026-12-17
- **Baseline**: `v2.5-editor-p407` (`4b87b58`)
- **Targets**: All 3 Cortex-M4F boards (**ST Nucleo-G474RE**, **Olimex STM32-E407**, **Olimex STM32-P407**) — all three already enable hardware `FPv4-SP` (`SCB->CPACR` CP10/CP11 full access) in `Reset_Handler`.
- **Primary Hardware Verification Target**: **Olimex STM32-P407** (`/dev/ttyUSB2`, J-Link Plus).
- **Build Flag**: `-D ENABLE_FLOAT=1` (default `1`; can be set to `0` to omit cleanly).

---

## 1. Floating-Point Model & Hardware Architecture

- **Format**: Hardware **IEEE-754 `binary32` (32-bit single-precision, 4 bytes/float)** via ARM Cortex-M4F **`FPv4-SP`** (`.fpu fpv4-sp-d16`).
  - Provides ~7.22 decimal digits of precision and range $\pm 3.4 \times 10^{38}$, satisfying the ANS Forth 94 / Forth 2012 requirement ($\ge 6$ significant decimal digits).
- **Separate Floating-Point Stack (`F:`)**:
  - Dedicated **1 KB SRAM stack (`0x20000400`–`0x200007FF`, 256 floats deep)** growing downward from `F0 = 0x20000800` (right below the compile-time Locals table at `0x20000800`).
  - Stack pointer **`FSP`** stored in User Area slot 42 (`UP + 168`), initialized to `0x20000800` in `forth_cold` and reset on `QUIT`/`ABORT` (and saved/restored in `CATCH`/`THROW` so exceptions never leak FP stack items).
  - Zero extra ARM core registers consumed; VFP primitives load `FSP` from `[up, #168]` and operate directly on hardware `s0`–`s2` registers.

### Memory & User Area Additions
| Location | Size / Offset | Name | Initial Value | Purpose |
| :--- | :---: | :--- | :--- | :--- |
| `0x20000400`–`0x200007FF` | 1 KB | FP Stack | top `0x20000800` | 256-deep IEEE-754 `binary32` stack (`F:`) |
| `UP + 168` | Slot 42 | `FSP` | `0x20000800` | Floating-point stack pointer |
| `UP + 172` | Slot 43 | `FPREC` | `7` | Significant digits for `F.` / `FS.` / `FE.` |

---

## 2. Word Set Scope

### Phase 1: 100% `FLOAT` Base (31/31) + Core `FLOAT-EXT` (15 Hardware & Printing Words)

| Category | Words | Implementation |
| :--- | :--- | :--- |
| **FP Stack (7)** | `FDEPTH`, `FDROP`, `FDUP`, `FSWAP`, `FOVER`, `FROT`, `FLITERAL` (`(FLIT)`) | Thumb-2 primitives + immediate `FLITERAL` |
| **Memory & Defining (8 + 6 ext)** | `F@`, `F!`, `FALIGN`, `FALIGNED`, `FLOAT+`, `FLOATS`, `FVARIABLE`, `FCONSTANT` + `SF@`, `SF!`, `SFALIGN`, `SFALIGNED`, `SFLOAT+`, `SFLOATS` | Thumb-2 `vldr`/`vstr` + high-level defining words |
| **VFPv4-SP Arithmetic (11 + 3 ext)** | `F+` (`vadd.f32`), `F-` (`vsub.f32`), `F*` (`vmul.f32`), `F/` (`vdiv.f32`), `FNEGATE` (`vneg.f32`), `FMIN`, `FMAX`, `F0=`, `F0<`, `F<`, `FLOOR`, `FROUND` + **`FABS`** (`vabs.f32`), **`FSQRT`** (`vsqrt.f32`), **`FTRUNC`**, **`F~`** | Hardware VFPv4-SP instructions |
| **Conversions (2 + 2 ext)** | `D>F`, `F>D` + **`S>F`** (`vcvt.f32.s32`), **`F>S`** (`vcvt.s32.f32`) | Hardware VFPv4-SP + 64-bit integer helpers |
| **Parsing & Output (2 + 5 ext)** | `>FLOAT`, `REPRESENT` + **`PRECISION`**, **`SET-PRECISION`**, **`F.`**, **`FS.`**, **`FE.`** | High-level Forth + VFP scaling |

### Phase 2 (Follow-On): Transcendental `FLOAT-EXT`
- `FSIN`, `FCOS`, `FSINCOS`, `FTAN`, `FATAN`, `FATAN2`, `FLN`, `FLOG`, `FEXP`, `F**` implemented via compact Horner/minimax polynomials using `LOCALS` and hardware `F*`/`F+`.

---

## 3. Kernel Integration Points

1. **`kernel/src/forth_kernel.S`**:
   - Add `#ifndef ENABLE_FLOAT` / `#define ENABLE_FLOAT 1` and `.fpu fpv4-sp-d16`.
2. **`kernel/src/forth_m4_prim.inc`**:
   - Initialize `FSP = 0x20000800` (`[up, #168]`) and `FPREC = 7` (`[up, #172]`) in `forth_cold`.
3. **`kernel/src/forth_m4_high.inc`**:
   - **`INTERPRET` float-literal hook**: When `BASE @ == 10` and `?NUMBER` fails, if the token contains `'E'` or `'e'` (ANS Forth §12.3.7), call `>FLOAT` — if valid, execute `FLITERAL` (works in both interpret and compile modes).
   - **`QUIT`**: Reset `0x20000800 FSP !`.
   - **`CATCH` / `THROW`**: Save and restore `FSP` alongside `LOCSP` so exceptions cleanly unwind the FP stack.
   - **`ENVIRONMENT?`**: Report `"FLOATING"` → `TRUE TRUE` and `"FLOATING-STACK"` → `256 TRUE` when `ENABLE_FLOAT=1`.
   - Include `#include "forth_float.inc"` under `#if ENABLE_FLOAT`.
4. **`kernel/src/forth_flash.inc`**:
   - Add `(FLIT)` (`XFLIT`) alongside `LIT` in `.Lcolon_loop` (under `#if ENABLE_FLOAT`) so inline 32-bit IEEE-754 float literals are copied verbatim into Flash without XT relocation.

---

## 4. Verification Plan (Live on STM32-P407 `/dev/ttyUSB2`)

1. Build all 3 targets (`pio run`) and confirm `-D ENABLE_FLOAT=0` also builds cleanly.
2. Flash **Olimex STM32-P407** via J-Link Plus and run **`tests/test_float.py`** on `/dev/ttyUSB2`:
   - `ENVIRONMENT?` (`FLOATING`, `FLOATING-STACK`).
   - All FP stack ops (`FDEPTH`, `FDUP`, `FDROP`, `FSWAP`, `FOVER`, `FROT`).
   - Hardware VFP arithmetic, `FSQRT`, `FABS`, `FLOOR`, `FROUND`, `FTRUNC`, `FMIN`, `FMAX`, `F0=`, `F0<`, `F<`, `F~`.
   - Conversions (`S>F`, `F>S`, `D>F`, `F>D`) including negative and large 64-bit values.
   - Memory (`FVARIABLE`, `FCONSTANT`, `F@`, `F!`, `SF@`, `SF!`, `FLOATS`, `FLOAT+`).
   - Parsing & formatting (`>FLOAT`, `REPRESENT`, `F.`, `FS.`, `FE.`, `PRECISION`, `SET-PRECISION`, and `INTERPRET` literals `3.14159E0`, `-2.5E-2`, `1E6`).
   - `CATCH`/`THROW` FP stack unwind (`FDEPTH == 0`).
   - **`FLASH-SAVE` + J-Link hardware reset** of a colon word with `FLITERAL`s (`: C>F 1.8E0 F* 32.0E0 F+ ;`).
