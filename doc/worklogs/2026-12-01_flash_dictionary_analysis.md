# Worklog: Flash Dictionary Extension Hardware Research & Proposal

- **Date**: 2026-12-01
- **Time**: 01:08 MST
- **Agent**: Antigravity Assistant
- **User**: beattidp
- **Branch**: `main`

---

## 1. Objective
Investigate the on-chip Flash memory architecture and self-programming (IAP) specifications of the two supported STM32 target MCUs — **STM32G474RET6** (ST Nucleo-G474RE) and **STM32F407ZGT6** (Olimex STM32-E407) — directly from the official ST Reference Manuals (`RM0440` and `RM0090`), and propose an implementation architecture for relocating compiled RAM Forth words into a persistent Flash extended dictionary with reset/restore support.

---

## 2. Research Findings
- **Current Firmware Footprint**: Verified via `readelf -S` on both `.pio/build/*/firmware.elf` binaries — both pure-assembly kernels are only `0x257C` bytes (~9.4 KB), fitting inside the first 16 KB of Flash.
- **STM32G474RET6 (RM0440 Ch. 3, Category 3)**:
  - 512 KB Flash, **page-erasable** (2 KB pages in Dual-Bank `DBANK=1`, 4 KB pages in Single-Bank `DBANK=0`).
  - **Strictly 64-bit double-word programming** (8-byte aligned) with 8-bit hardware ECC; cannot re-write non-erased double-words (`PROGERR`).
  - Supports Read-While-Write (RWW) across Bank 1 (`0x08000000`) and Bank 2 (`0x08040000`) when `DBANK=1`.
- **STM32F407ZGT6 (RM0090 Ch. 3)**:
  - 1024 KB Flash, **sector-erasable** with non-uniform sector sizes (4×16 KB, 1×64 KB, 7×128 KB), single-bank (no RWW; CPU stalls on Flash fetch while `BSY=1`).
  - Supports **32-bit word (`x32`)** programming at 2.7–3.6 V (`PSIZE=10b`), no ECC.

---

## 3. Deliverables Created
- Created [2026-12-01_flash_dictionary_extension_plan.md](file:///home/beattidp/Documents/antigravity/forth-cortex-m4/doc/plans/2026-12-01_flash_dictionary_extension_plan.md) detailing the hardware comparison, unified Flash layout (`0x08040000` vs `0x08010000`), 16-byte metadata header with `ROM_LATEST` validation, structured RAM-to-Flash relocation rules (LFA, CFA Thumb-2 `BL`, XTs, branch targets, `LIT`/`S"` skipping), incremental erase-and-reprogram flow, and board-specific assembly HAL functions.
