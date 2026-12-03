# Design Plan: Olimex STM32-E407 SDIO microSD Driver + Forth 2012 `BLOCK` Word Set

- **Date**: 2026-12-03
- **Baseline**: `v2.3-core-exception` (`9372524`)
- **Target Hardware**: **Olimex STM32-E407** (`STM32F407ZGT6`, 168 MHz, `PLLQ = 7` → **48.0 MHz `SDIO48CK`** already configured in `boot_olimex_e407.S`, onboard microSD slot wired to `SDIO`)
- **Multi-Board Compatibility**: `nucleo_g474re` builds cleanly with weak no-op SD stubs (`sd_init`/`sd_read_sector`/`sd_write_sector` returning `-1`).

---

## 1. Goals & Standards Scope

Implement a pure-assembly **STM32F407 SDIO microSD block driver** and **100% ANS Forth 94 / Forth 2012 `BLOCK` (8/8) + `BLOCK-EXT` (6/6)** word sets:

- **Low-Level SDIO HAL Words** (`SD` vocabulary / primitives):
  - `SD-INIT ( -- ior )`, `SD-READ ( addr lba -- ior )`, `SD-WRITE ( addr lba -- ior )`, `SD-INFO ( -- )`, `BLOCK-OFFSET ( -- a-addr )`
- **`BLOCK` Base (8/8)**:
  - `BLK`, `BLOCK`, `BUFFER`, `EVALUATE` (updated to save/restore `BLK`), `FLUSH`, `LOAD`, `SAVE-BUFFERS`, `UPDATE`
- **`BLOCK-EXT` (6/6)**:
  - `EMPTY-BUFFERS`, `LIST`, `REFILL`, `SCR`, `THRU`, `\` (updated for 64-char block lines when `BLK @ > 0`)

---

## 2. Olimex STM32-E407 microSD Hardware Interface

| microSD Pin | Signal | STM32F407 Pin | AF | GPIO Config |
| :---: | :--- | :---: | :---: | :--- |
| 1 | `DAT2` | `PC10` | AF12 (`SDIO_D2`) | Very High Speed, Pull-Up |
| 2 | `CD/DAT3` | `PC11` | AF12 (`SDIO_D3`) | Very High Speed, Pull-Up |
| 3 | `CMD` | `PD2` | AF12 (`SDIO_CMD`) | Very High Speed, Pull-Up |
| 4 | `VDD` | `3.3V` | — | Always powered |
| 5 | `CLK` | `PC12` | AF12 (`SDIO_CK`) | Very High Speed, No Pull |
| 6 | `VSS` | `GND` | — | Ground |
| 7 | `DAT0` | `PC8` | AF12 (`SDIO_D0`) | Very High Speed, Pull-Up |
| 8 | `DAT1` | `PC9` | AF12 (`SDIO_D1`) | Very High Speed, Pull-Up |

- **Clocks**: `GPIOC` and `GPIOD` are already enabled in `boot_olimex_e407.S`, and `PLLQ = 7` already provides **48.0 MHz** to `SDIO`. Driver enables `SDIOEN` (`RCC_APB2ENR` bit 11).
- **Clock Dividers & Errata Safety**:
  - Card identification: `CLKDIV = 118` → `48 MHz / 120 = 400 kHz` (1-bit bus).
  - Data transfer: `CLKDIV = 6` → `48 MHz / 8 = 6.0 MHz` (1-bit bus, polled FIFO, `HWFC_EN = 0` to avoid STM32F407 errata ES0182). At 168 MHz CPU, 1-bit @ 6 MHz gives ~224 CPU cycles per 32-bit FIFO word (~1.3 ms per 1024-byte Forth block) with zero underrun/overrun risk.
- **Card Detection**: No dedicated mechanical CD GPIO on E407; presence is detected cleanly via `CMD0`/`CMD8`/`ACMD41` timeout during `SD-INIT`.

---

## 3. SDIO Pure-Assembly Driver (`boards/olimex_e407/src/sdio_e407.S`)

### 3.1 Initialization Sequence (`sd_init() -> r0`)
1. Enable `RCC_APB2ENR.SDIOEN` (bit 11); configure `PC8`–`PC12` and `PD2` to AF12.
2. `SDIO_POWER = 0x03` (Power ON); `SDIO_CLKCR = 118 | (1 << 8)` (400 kHz, 1-bit, `CLKEN = 1`). Delay ≥ 74 SDIO clocks (~200 µs).
3. `CMD0` (arg `0`, no response) — reset card to Idle.
4. `CMD8` (arg `0x000001AA`, short R7) — check SDv2 & 2.7–3.6V support.
5. Loop `CMD55` (arg `0`, R1) + `ACMD41` (arg `0x40100000` if SDv2 else `0x00100000`, R3) up to 1000 iterations until OCR bit 31 = 1. Record OCR bit 30 (`CCS`) into `sd_is_sdhc` (1 = SDHC/SDXC block-addressed, 0 = SDSC byte-addressed).
6. `CMD2` (long R2) — read CID.
7. `CMD3` (short R6) — read 16-bit `RCA`.
8. `CMD9` (arg `RCA << 16`, long R2) — parse CSD (`CSD_STRUCTURE` v2 or v1) to compute total 512-byte sector count `sd_sectors`.
9. `CMD7` (arg `RCA << 16`, short R1b) — select card into `TRAN` state.
10. `CMD16` (arg `512`, short R1) — enforce 512-byte block length.
11. Switch `SDIO_CLKCR = 6 | (1 << 8)` (6.0 MHz transfer clock).

### 3.2 Sector Read & Write (`sd_read_sector`, `sd_write_sector`)
- **`sd_read_sector(r0 = lba, r1 = dst_buf) -> r0`**:
  - Converts `lba <<= 9` if `!sd_is_sdhc`.
  - Clears `SDIO_ICR = 0x00C007FF`; configures `DTIMER = 0x00FFFFFF`, `DLEN = 512`, `DCTRL = (9 << 4) | (1 << 1) | 1` (512 B, card→MCU, `DTEN`).
  - Issues `CMD17` (READ_SINGLE_BLOCK); polls `SDIO_STA` draining 128 × 32-bit words from `SDIO_FIFO` (`0x40012C80`) until `DATAEND` or error (`DCRCFAIL | DTIMEOUT | RXOVERR`).
- **`sd_write_sector(r0 = lba, r1 = src_buf) -> r0`**:
  - Converts `lba <<= 9` if `!sd_is_sdhc`.
  - Issues `CMD24` (WRITE_SINGLE_BLOCK); configures `DTIMER`, `DLEN = 512`, `DCTRL = (9 << 4) | 1` (512 B, MCU→card, `DTEN`).
  - Feeds 128 × 32-bit words into `SDIO_FIFO` until `DATAEND` or error (`DCRCFAIL | DTIMEOUT | TXUNDERR`).
  - Polls `CMD13` (SEND_STATUS) until card state returns to `TRAN` (`((R1 >> 9) & 0xF) == 4`) so writes are fully committed.

### 3.3 Disk Format & Partition Detection (`SD-PROBE`) + Pluggable Block Backend
- **Read-Only Disk & Partition Inspector (`SD-PROBE`)**: Built in pure Forth atop `SD-READ`, inspects LBA 0 and LBA 1+ without writing a byte:
  - **MBR (LBA 0, `0x55AA` @ +510)**: Lists all 4 partition entries (type, start LBA, sector count), recognizing FAT16/FAT32 (`0x06`/`0x0B`/`0x0C`/`0x0E`), Linux (`0x83`), Raw/Non-FS (`0xDA`), Protective GPT (`0xEE`), and BSD slices (`0xA5` FreeBSD, `0xA6` OpenBSD, `0xA9` NetBSD).
  - **GPT (LBA 1, `"EFI PART"`)**: Parses GPT header and partition entries.
  - **BSD Disklabel (`0x82564557` `DISKMAGIC`)**: Checked both at LBA 1 (dangerously-dedicated BSD disk) and at `slice_start + 1` inside MBR `0xA5`/`0xA6`/`0xA9` slices, listing BSD partitions (`a`..`p`), offsets, sizes, and filesystem types (4.2BSD/FFS, swap, unused).
  - **Superfloppy FAT16/FAT32**: Detects VBR directly at LBA 0 (`"FAT"`/`"FAT32"`).
- **Raw Block Device vs. Block-File Abstraction**:
  - `BLOCK` I/O goes through two vectored hooks (or partition-bound `BLOCK-OFFSET` + `BLOCK-LIMIT`):
    - **Raw partition / raw disk**: `LBA = BLOCK-OFFSET + 2*u` (supports coexisting with a FAT32 or BSD partition by targeting a dedicated partition/slice).
    - **Future FAT32 block-file**: Once FAT32 / `FILE` is added, the same `BLOCK` cache can map `BLOCK u` to a host-editable `BLOCKS.FB` file with zero changes to `BLOCK`/`BUFFER`/`LOAD`/`LIST`/`EDITOR`.

### 3.4 Full-Screen VT100 Block Editor (`EDITOR` Vocabulary)
- Leverages existing `AT-XY` (`forth_m4_high.inc`), `KEY`/`KEY?`, `SEARCH` (`VOCABULARY EDITOR`), and `LOCALS` (`{: ... :}`).
- Adds `PAGE` (ANSI `ESC [ 2 J ESC [ H`, completing `FACILITY` base 3/3 = 100%).
- Provides `EDIT ( u -- )`: 16×64 interactive full-screen editor over VT100 serial console with arrow-key cursor movement (`ESC [ A/B/C/D`), printable ASCII editing, `Backspace`, `Enter` (next line), `Ctrl-S` (`UPDATE` + `SAVE-BUFFERS`), `Ctrl-N`/`Ctrl-P` (next/prev block), and `Ctrl-Q` (exit).

### 3.5 Phased Execution
- **Phase A**: `sdio_e407.S` (`SD-INIT`, `SD-READ`, `SD-WRITE`, `SD-INFO`) + read-only `SD-PROBE` → inspect the live BSD-partitioned SD card on the E407 first.
- **Phase B**: 4 KB LRU cache + 100% `BLOCK` & `BLOCK-EXT` (14/14 words), partition-aware / vectored backend.
- **Phase C**: `PAGE` + `VOCABULARY EDITOR` (`EDIT` VT100 16×64 block editor).
- **Phase D (Future)**: FAT32 filesystem + `FILE` word set + `BLOCKS.FB` block-file mounting.

---

## 4. SRAM Block Cache & User Area Layout

To stay 100% portable across STM32F407 and STM32G474 without touching CCM RAM or `RELOC_TAB_BASE` (`0x20017000`):

| Address Range | Size | Purpose |
| :--- | :---: | :--- |
| `0x20002000`–`0x20015FBF` | ~80 KB | RAM Dictionary (`DP`) & `FLASH-SAVE` staging buffer (cap updated from `0x20017000` to `0x20015FC0`) |
| `0x20015FC0`–`0x20015FFF` | 64 B | **4 Block Cache Descriptors** (4 × 16 B: `blk_num`, `flags`, `age`, `buf_addr`) |
| `0x20016000`–`0x20016FFF` | 4 KB | **4 × 1024-byte Forth Block Buffers** |

### User Area Additions (`UP = 0x20001040`)
| Slot | Offset | Name | Initial Value | Purpose |
| :---: | :---: | :--- | :--- | :--- |
| **33** | `+132` | `BLK` | `0` | Current block being interpreted (`0` = console / `EVALUATE`) |
| **34** | `+136` | `SCR` | `0` | Most recently `LIST`ed block number |
| **35** | `+140` | `CURBUF` | `0` | Pointer to descriptor of most recently accessed block buffer (for `UPDATE`) |
| **36** | `+144` | `BLKAGE` | `0` | Monotonic LRU counter for cache eviction |
| **37** | `+148` | `BLKOFF` | `2048` (configurable) | Starting 512-byte SD LBA for Forth block 0 (`BLOCK-OFFSET`) |

---

## 5. Forth `BLOCK` & `BLOCK-EXT` Implementation

- **Kernel Integration**:
  - **`EVALUATE`**: saves `BLK @`, sets `0 BLK !`, executes `INTERPRET`, restores `BLK !` (Forth 2012 §7.6.1.1360).
  - **`\`**: when `BLK @ > 0`, rounds `>IN` up to the next 64-byte line boundary (`>IN @ 63 + -64 AND` or `>IN @ 64 / 1+ 64 *`) instead of skipping to end of the 1024-byte block (Forth 2012 §7.6.2.2535).
  - **`QUIT`**: resets `0 BLK !`.
- **High-Level Block Words**:
  - `EMPTY-BUFFERS`: zeros all 4 descriptor `blk_num`/`flags` fields and `CURBUF`.
  - `BUFFER ( u -- a-addr )`: returns existing slot if `u` is cached; otherwise picks an empty or oldest (LRU) slot, writes it back to SD if `DIRTY`, sets `blk_num = u`, `flags = VALID`, updates `age` and `CURBUF`, returns `buf_addr`.
  - `BLOCK ( u -- a-addr )`: if `u` is cached, updates `age`/`CURBUF` and returns `buf_addr`; on miss, calls `BUFFER` then reads 2 × 512 B sectors via `SD-READ` (throwing `-37` on I/O error).
  - `UPDATE ( -- )`: sets `DIRTY` bit in `CURBUF @` descriptor (if non-zero).
  - `SAVE-BUFFERS ( -- )`: iterates all 4 slots; for each `VALID & DIRTY` slot, writes 2 sectors via `SD-WRITE` and clears `DIRTY`.
  - `FLUSH ( -- )`: `SAVE-BUFFERS EMPTY-BUFFERS`.
  - `LOAD ( i*x u -- j*x )`: saves `'SOURCE`, `>IN`, `BLK`; sets `u BLK !`, `u BLOCK 1024 'SOURCE 2!`, `0 >IN !`; runs `INTERPRET` inside `CATCH` (or restores `BLK`/`'SOURCE`/`>IN` before rethrowing!).
  - `THRU ( i*x u1 u2 -- j*x )`: `1+ SWAP DO I LOAD LOOP`.
  - `LIST ( u -- )`: `DUP SCR ! BLOCK` then prints 16 lines of 64 characters with `0..15` line prefixes.
  - `REFILL ( -- flag )`: advances `BLK` + loads next block when `BLK @ > 0`, reads console line when `BLK @ == 0`.
  - `ENVIRONMENT?`: add `"BLOCK"` → `TRUE TRUE` and `"BLOCK-EXT"` → `TRUE TRUE`.

---

## 6. Verification Plan (Olimex STM32-E407 Live microSD)

1. Build both `olimex_e407` and `nucleo_g474re` (confirm zero regressions on Nucleo-G474RE).
2. Flash **Olimex STM32-E407** and run `SD-INIT` + `SD-INFO` first (read-only!) to inspect the inserted SD card's type, capacity, and MBR status before performing any writes.
3. Run an automated hardware test suite (`tests/test_sd_block.py`) verifying:
   - `SD-INIT`, `SD-INFO`, raw `SD-READ` of LBA 0.
   - `BUFFER`, `UPDATE`, `SAVE-BUFFERS`, `EMPTY-BUFFERS`, `BLOCK` read-back across a real J-Link hardware reset (confirming true non-volatile SD persistence!).
   - LRU cache eviction across >4 distinct blocks (`BLOCK 10`..`BLOCK 15`) with dirty write-back.
   - `LIST`, `SCR`, `LOAD`, `THRU`, `\` 64-char line skipping inside blocks, and `EVALUATE` preserving `BLK`.
   - `FLASH-SAVE` regression check (`test_flash_dict.py`) confirming 80 KB staging limit works cleanly.
