# Feature: ANS Forth 94 / Forth 2012 `FILE` (21/21) & `FILE-EXT` (8/8) over FAT32

## Overview
Implements a pure-assembly **FAT32 filesystem engine** (`kernel/src/forth_fat32.inc`) and **100% of ANS Forth 94 / Forth 2012 `FILE` (21/21 Base) and `FILE-EXT` (8/8 Ext)** (`kernel/src/forth_file.inc`), gated by `-D ENABLE_FILE` (defaults to `ENABLE_SD`: enabled on Olimex STM32-E407 and STM32-P407, omitted on Nucleo-G474RE).

## Architecture & Implementation
- **Shared SD HAL**: Calls `sd_init`, `sd_read_sector`, `sd_write_sector`, and `sd_get_info`, so the exact same FAT32 + `FILE` implementation runs over **SDIO** on `olimex_e407` and **SPI3** on `olimex_p407`.
- **4 KB Dedicated SRAM Workspace (`0x2001D000`–`0x2001DFFF`)**:
  - `fat_vol` (64 B): mounted FAT32 geometry and FAT sector cache tag.
  - `fat_fds` (192 B): 4 concurrent open file descriptors (`fid = 1..4`, 48 B each).
  - `fat_sec_buf` (512 B) & `fat_tbl_buf` (512 B): data/directory and cached FAT sector buffers.
  - `file_line_buf` (256 B): `REFILL` line buffer for `INCLUDE-FILE` / `INCLUDED`.
  - `req_list` (512 B): 16 × 32 B table tracking included filenames for `REQUIRE` / `REQUIRED`.
- **Volume Management**:
  - `FAT-MOUNT`: auto-detects FAT32 in superfloppy LBA 0, MBR (`0x0B`/`0x0C`), or GPT (`EFI PART`).
  - `FAT-FORMAT`: writes clean MBR (`type=0x0C`, start LBA 2048), FAT32 BPB + backup BPB + FSInfo, initializes FAT1/FAT2, zeroes root cluster 2, and mounts immediately.
  - `DIR`: lists 8.3 root directory entries.
- **Complete `FILE` (21/21) & `FILE-EXT` (8/8)**:
  - Access modes: `R/O`, `W/O`, `R/W`, `BIN`.
  - File I/O: `OPEN-FILE`, `CREATE-FILE`, `CLOSE-FILE`, `FLUSH-FILE`, `READ-FILE`, `WRITE-FILE`, `READ-LINE`, `WRITE-LINE`, `FILE-POSITION`, `FILE-SIZE`, `REPOSITION-FILE`, `RESIZE-FILE`, `DELETE-FILE`, `RENAME-FILE`, `FILE-STATUS`.
  - Source loading: `SOURCE-ID` (`SRCID` user slot 44), `REFILL` (extended for open files), `INCLUDE-FILE` (exception-safe via `CATCH`), `INCLUDED`, `INCLUDE`, `REQUIRED`, `REQUIRE`, `S\"` (Forth 2012 escaped string literals).
- **Boot `.bss` Zeroing Fix**: Added `_sbss`..`_ebss` zeroing to `Reset_Handler` in all 3 board boot files (`boot_nucleo_g474re.S`, `boot_olimex_e407.S`, `boot_olimex_p407.S`).

## Verification
- Built cleanly across all 3 boards (`nucleo_g474re`: 31,292 B Flash / 800 B RAM; `olimex_e407`: 45,128 B / 820 B; `olimex_p407`: 45,112 B / 820 B).
- Verified live on **Olimex STM32-E407** (`/dev/ttyUSB1`, SDIO):
  - `tests/test_file.py --format`: **33/33 assertions passed** (including `FAT-FORMAT`, `FAT-MOUNT`, `CREATE-FILE`, `WRITE-LINE`, `READ-LINE`, `REPOSITION-FILE`, `RESIZE-FILE`, `RENAME-FILE`, `DELETE-FILE`, `INCLUDED`, `REQUIRE`, `INCLUDE`, `SOURCE-ID`, and `S\"`).
