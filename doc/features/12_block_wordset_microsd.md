# Feature 12 (Phase B): Forth 2012 `BLOCK` & `BLOCK-EXT` Word Sets (microSD-Backed)

- **Date**: 2026-12-03
- **Target Verification**: Olimex STM32-E407 (`STM32F407ZGT6`, 4 GB SDHC microSD card); clean build verified on ST Nucleo-G474RE (`STM32G474RET6`)
- **Firmware Size**: 23,176 bytes (`olimex_e407`) / 21,912 bytes (`nucleo_g474re`) — 303 total kernel words

---

## 1. Standards Coverage Achieved
- **`BLOCK` (Base)**: **8 / 8 (100.0%)** — `BLK`, `BLOCK`, `BUFFER`, `EVALUATE`, `FLUSH`, `LOAD`, `SAVE-BUFFERS`, `UPDATE`
- **`BLOCK-EXT`**: **6 / 6 (100.0%)** — `EMPTY-BUFFERS`, `LIST`, `REFILL`, `SCR`, `THRU`, `\`

---

## 2. Architecture
- **4-Slot 4 KB LRU Block Cache (`kernel/src/forth_block.inc`)**:
  - Descriptors (`0x20015FC0`–`0x20015FFF`, 4 × 16 B): `blk_num`, `flags` (bit 0 `VALID`, bit 1 `DIRTY`), `age`, `buf_addr`.
  - Buffers (`0x20016000`–`0x20016FFF`, 4 × 1024 B).
  - Automatic LRU eviction writes dirty buffers back via `'BLK-WRITE` before reassigning a slot; `FLASH-SAVE` staging cap updated to `0x20015FC0` (~80 KB).
- **Vectored Block I/O (`'BLK-READ`, `'BLK-WRITE`)**:
  - Default raw-SD backend (`(SD-BLK-READ)`, `(SD-BLK-WRITE)`) maps block `u` to 2 × 512-byte sectors at `BLOCK-OFFSET @ + 2*u` (default `BLOCK-OFFSET = 2048`, preserving LBA 0 MBR / early partition sectors).
  - Vectored XTs allow future filesystem-backed block files (e.g. FAT32 `BLOCKS.FB`) with zero changes to `BLOCK`/`BLOCK-EXT`/`EDITOR`.
- **Kernel Integration (`kernel/src/forth_m4_high.inc`, `boards/olimex_e407/src/sdio_e407.S`)**:
  - `EVALUATE` saves/restores `BLK` and sets `0 BLK !`.
  - `\` advances `>IN` to the next 64-char line boundary when `BLK @ > 0`.
  - `LOAD` runs `INTERPRET` inside `CATCH` so exceptions always restore `BLK`, `>IN`, and `'SOURCE`.
  - `sd_get_info` checks `RCC_APB2ENR.SDIOEN` so warm MCU resets (`SYSRESETREQ`, which preserve SRAM) automatically invalidate stale `"SDOK"` state and re-initialize `SDIO` on first access.

---

## 3. Verification (Olimex STM32-E407 Live microSD)
- `pio run -e nucleo_g474re -e olimex_e407`: **SUCCESS** (0 warnings, 0 errors).
- `python3 tests/test_sd_block.py --port /dev/ttyUSB0`: **30/30 PASS** — `ENVIRONMENT?`, `BUFFER`/`UPDATE`/`SAVE-BUFFERS`/`EMPTY-BUFFERS`/`BLOCK`, 6-block LRU eviction, real J-Link hardware reset persistence, `LIST`/`SCR`, `LOAD`/`THRU` with `\` 64-char comments and `{: ... :}` locals, and `SD-PROBE` confirming LBA 0 MBR + FreeBSD P1 remained untouched.
