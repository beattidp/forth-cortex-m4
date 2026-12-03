# Worklog: Phase B — Forth 2012 BLOCK & BLOCK-EXT Word Sets on microSD

- **Date**: 2026-12-03
- **Time**: 10:27 MST
- **Agent**: Antigravity Assistant
- **User**: beattidp
- **Branch**: `main`

---

## 1. Objective
Implement Phase B of the microSD/BLOCK plan: 4 KB LRU block cache, vectored block I/O (`'BLK-READ`, `'BLK-WRITE`, `BLOCK-OFFSET`), and 100% Forth 2012 `BLOCK` (8/8) + `BLOCK-EXT` (6/6), verified live on the Olimex STM32-E407 microSD card across a real hardware reset.

---

## 2. Changes Made
- **`kernel/src/forth_m4_prim.inc`**: Initialized `BLK`, `SCR`, `CURBUF`, `BLKAGE`, `BLOCK-OFFSET` (`2048`), `'BLK-READ`, `'BLK-WRITE`, and zeroed the 64-byte block cache descriptor table (`0x20015FC0`) in `forth_cold`.
- **`kernel/src/forth_m4_high.inc`**: Added `BLK`, `SCR`, `CURBUF`, `BLKAGE`, `BLOCK-OFFSET`, `'BLK-READ`, `'BLK-WRITE` user variables; updated `EVALUATE` (save/restore `BLK`), `\` (64-char block line skipping), `QUIT` (`0 BLK !`), and `ENVIRONMENT?` (`BLOCK`, `BLOCK-EXT`).
- **`kernel/src/forth_block.inc`**: Implemented 4-slot 4 KB LRU cache (`0x20016000`–`0x20016FFF`), raw-SD 2-sector block backend (`(SD-BLK-READ)` / `(SD-BLK-WRITE)`), and `EMPTY-BUFFERS`, `BUFFER`, `BLOCK`, `UPDATE`, `SAVE-BUFFERS`, `FLUSH`, `LOAD`, `THRU`, `LIST`, `REFILL`.
- **`kernel/src/forth_flash.inc`** & **`kernel/src/forth_sd.inc`**: Capped `FLASH-SAVE` staging at `0x20015FC0` and moved `SD-PROBE` scratch buffers to `0x20017000`/`0x20017200` so `SD-PROBE` never disturbs cached blocks.
- **`boards/olimex_e407/src/sdio_e407.S`**: Added `RCC_APB2ENR.SDIOEN` check in `sd_get_info` to invalidate stale `"SDOK"` SRAM state after warm `SYSRESETREQ` resets.
- **`tests/test_sd_block.py`**: Added 30-check live microSD hardware test suite (including LRU eviction across 6 blocks and real J-Link hardware reset persistence).
- **Docs**: Updated `doc/specification.md`, `doc/user-manual.md`, and created `doc/features/12_block_wordset_microsd.md`.

---

## 3. Verification Results
- `pio run -e nucleo_g474re -e olimex_e407`: **SUCCESS** (`21,912 B` G474 / `23,176 B` E407).
- Mechanical coverage check: **`BLOCK` 8/8 (100%)**, **`BLOCK-EXT` 6/6 (100%)** (303 total kernel words).
- `python3 tests/test_sd_block.py --port /dev/ttyUSB0`: **30/30 PASS**.
