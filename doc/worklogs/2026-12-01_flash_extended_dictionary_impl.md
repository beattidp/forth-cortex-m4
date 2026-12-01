# Worklog: Persistent Flash Extended Dictionary Implementation & Hardware Verification

- **Date**: 2026-12-01
- **Time**: 03:02 MST
- **Agent**: Antigravity Assistant
- **User**: beattidp
- **Branch**: `main`

---

## 1. Objective
Implement the persistent Flash Extended Dictionary at `0x08010000` (64 KB) for both **ST Nucleo-G474RE (`STM32G474RET6`)** and **Olimex STM32-E407 (`STM32F407ZGT6`)** with:
- Writable flashed `VARIABLE` and `VARIABLE ... ALLOT` support via dedicated SRAM variable area (`VDP` at `0x20018000`–`0x2001DFFF`, 24 KB).
- Incremental multi-save support (`FLASH-SAVE`), factory restoration (`FLASH-RESET`), and status inspection (`FLASH-INFO`).
- Full pure-assembly Flash IAP drivers and live hardware verification across real MCU resets on both boards.

---

## 2. Implementation Summary
1. **SRAM & Flash Configuration (`kernel/include/forth_config.h`, `kernel/src/forth_kernel.S`)**:
   - Defined `FORTH_FLASH_DICT_BASE = 0x08010000` (64 KB), `FORTH_RELOC_TABLE_BASE = 0x20017000` (4 KB), and `FORTH_VAR_BASE = 0x20018000` (24 KB).
   - Initialized User Area slot 10 (`VDP`) to `0x20018000` in `uinit_data`.
2. **Board-Specific Pure-Assembly Flash Drivers**:
   - **STM32G474RE (`boards/nucleo_g474re/src/boot_nucleo_g474re.S`)**: Added `flash_erase_dict` (runtime `FLASH_OPTR[22]` `DBANK` detection for 2 KB Bank 1 Pages 32..63 vs. 4 KB Pages 16..31) and `flash_program_buf` (strictly 64-bit double-word ECC programming + Flash cache flush).
   - **STM32F407ZGT6 (`boards/olimex_e407/src/boot_olimex_e407.S`)**: Added `flash_erase_dict` (Sector 4 64 KB erase, `PSIZE=x32`) and `flash_program_buf` (32-bit word programming + ART cache flush).
   - Fixed register clobber in `g4_flash_flush_caches` / `f4_flash_flush_caches` (switched scratch regs from `r2/r3` to `r0/r1` so `flash_program_buf`'s `r3` status is preserved).
3. **Kernel Relocator & Forth Words (`kernel/src/forth_flash.inc`, `kernel/src/forth_m4_prim.inc`, `kernel/src/forth_m4_high.inc`)**:
   - Implemented 2-pass word-by-word RAM-to-Flash relocator (`forth_flash_save_impl`) handling LFA links, direct Flash Thumb-2 `BL` CFA re-encoding, writable `dovar` → `docon` + `VDP` relocation, colon thread XTs, inline branch targets, `LIT` / `[']`, `(S")` strings, and `(DOES>)`.
   - Added boot-time header validation (`MAGIC="FORT"` & `KERNEL_END == ROM_LATEST`) and `VDP` RAM zero-initialization in `forth_cold`.
   - Added `FLASH-SAVE`, `FLASH-RESET`, and `FLASH-INFO` words (included before `ROM_LATEST`).
4. **Automated Hardware Test Suite (`tests/test_flash_dict.py`)**:
   - End-to-end test covering `FLASH-RESET`, `FLASH-INFO`, Batch 1 `FLASH-SAVE`, incremental Batch 2 `FLASH-SAVE` (including `VARIABLE ... ALLOT`), real hardware MCU reset (OpenOCD SRST / J-Link reset), post-reset execution & variable writes, and final `FLASH-RESET` restoration.

---

## 3. Hardware Verification Results
- **Firmware Footprint**: `nucleo_g474re` = 12,344 bytes (2.4% Flash); `olimex_e407` = 12,272 bytes (1.2% Flash).
- **ST Nucleo-G474RE (`/dev/ttyACM0`)**: Passed existing regression suite (`tests/test_nucleo_g474re.py`) AND full 8-step Flash Extended Dictionary suite (`tests/test_flash_dict.py`) including real hardware reset.
- **Olimex STM32-E407 (`/dev/ttyUSB0`)**: Passed full 8-step Flash Extended Dictionary suite (`tests/test_flash_dict.py`) including real hardware reset.
