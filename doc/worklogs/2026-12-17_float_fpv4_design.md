# Worklog: Design Plan for Hardware FPv4-SP FLOAT Word Set

- **Date**: 2026-12-17
- **Time**: 12:36 MST
- **Agent**: Antigravity Assistant
- **User**: beattidp
- **Branch**: `main`

---

## 1. Objective
Draft a kernel-accurate design plan for **Milestone 1 (`FLOAT` word set)** using the Cortex-M4F hardware **`FPv4-SP`** single-precision FPU across all three supported STM32 boards.

---

## 2. Design Highlights
- **Dedicated 1 KB FP Stack** at `0x20000400`–`0x200007FF` (256 IEEE-754 `binary32` floats, top `0x20000800`), pointer `FSP` in User Area slot 42 (`UP + 168`) and `FPREC` in slot 43 (`UP + 172`).
- **Phase 1 Scope**: 100% `FLOAT` base (31/31) + high-value `FLOAT-EXT` (`FABS`, `FSQRT`, `FTRUNC`, `F~`, `S>F`, `F>S`, `PRECISION`, `SET-PRECISION`, `F.`, `FS.`, `FE.`, `SF@`/`SF!`/`SFALIGN`/`SFLOAT+`/`SFLOATS`), guarded by `-D ENABLE_FLOAT=1`.
- **Full Kernel Integration**: `.fpu fpv4-sp-d16`, `INTERPRET` float-literal hook (`E`/`e` when `BASE = 10`), `CATCH`/`THROW` `FSP` unwind, `ENVIRONMENT?` (`FLOATING`, `FLOATING-STACK`), and `(FLIT)` inline-cell skip in `forth_flash.inc` for `FLASH-SAVE` persistence.

---

## 3. Deliverables Created
- Created [2026-12-17_float_fpv4_plan.md](file:///home/beattidp/Documents/antigravity/forth-cortex-m4/doc/plans/2026-12-17_float_fpv4_plan.md).
