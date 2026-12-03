# Session State

- **Updated**: 2026-12-01 03:14 MST
- **Branch**: `main` (HEAD `5911b3a`, synced with `origin/main`, tag `v2.1-flash-dict` pushed)

## Current Goal
Completed and released **`v2.1-flash-dict`** — Persistent Flash Extended Dictionary (`0x08010000`, 64 KB) with writable flashed variables on both **ST Nucleo-G474RE (`STM32G474RET6`)** and **Olimex STM32-E407 (`STM32F407ZGT6`)**. Ready for the next milestone.

## Completed Recently
- Implemented pure-assembly Flash IAP drivers (`flash_erase_dict`, `flash_program_buf`):
  - `boards/nucleo_g474re/src/boot_nucleo_g474re.S` (runtime `DBANK` 2 KB / 4 KB page erase + 64-bit ECC double-word programming + Flash cache flush).
  - `boards/olimex_e407/src/boot_olimex_e407.S` (Sector 4 64 KB erase + 32-bit `x32` word programming + ART cache flush).
- Implemented 2-pass RAM-to-Flash word relocator and Forth words (`FLASH-SAVE`, `FLASH-RESET`, `FLASH-INFO`) in `kernel/src/forth_flash.inc`, with boot-time header discovery (`MAGIC="FORT"` & `KERNEL_END == ROM_LATEST`) in `kernel/src/forth_m4_prim.inc`.
- Added writable flashed variable support (`VARIABLE` and `VARIABLE ... ALLOT`) backed by 24 KB SRAM (`VDP` at `0x20018000`–`0x2001DFFF`).
- Verified live on both connected hardware boards via `tests/test_flash_dict.py` across incremental saves, real MCU hardware resets (OpenOCD SRST / J-Link reset), writable variables, and `FLASH-RESET` restoration.
- Drafted `doc/specification.md`, `doc/user-manual.md`, `doc/features/08_flash_extended_dictionary.md`, updated `README.md`, logged work in `doc/worklogs/`, tagged `v2.1-flash-dict`, and pushed `main` + tag to `origin`.

## In Progress / Blockers
- None (clean release; `.agents/` and `STATE.md` remain untracked locally).

## Exact Next Step
Select the next milestone with the user (e.g., additional STM32 board ports, turnkey/auto-run word on cold boot, interrupt-driven UART/ring buffer, or peripheral/GPIO/SPI/I2C Forth vocabularies).

## Active Files
- `doc/specification.md`
- `doc/user-manual.md`
- `README.md`
- `kernel/src/forth_flash.inc`
- `boards/nucleo_g474re/src/boot_nucleo_g474re.S`
- `boards/olimex_e407/src/boot_olimex_e407.S`
- `tests/test_flash_dict.py`
