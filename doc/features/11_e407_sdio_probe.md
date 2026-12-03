# Feature 11 (Phase A): Olimex STM32-E407 SDIO microSD Driver & Read-Only Partition Inspector

- **Date**: 2026-12-03
- **Target Verification**: Olimex STM32-E407 (`STM32F407ZGT6`, 4 GB SDHC microSD card); clean build verified on ST Nucleo-G474RE via weak HAL stubs
- **Firmware Size**: 20,472 bytes (`olimex_e407`) / 19,228 bytes (`nucleo_g474re`)

---

## 1. Pure-Assembly STM32F407 SDIO Driver (`boards/olimex_e407/src/sdio_e407.S`)
- Configures `PC8`–`PC11` (`SDIO_D0`–`D3`), `PC12` (`SDIO_CK`), `PD2` (`SDIO_CMD`) on **AF12** (Very High Speed, pull-ups on `D0`–`D3` & `CMD`), using the existing 48.0 MHz `PLLQ = 7` `SDIO48CK`.
- Runs full SDv1/SDv2/SDHC/SDXC initialization at 400 kHz (`CLKDIV = 118`): `CMD0` → `CMD8` → `CMD55`/`ACMD41` → `CMD2` → `CMD3` → `CMD9` (CSD v1/v2 sector count) → `CMD7` → `CMD16`, then switches to **6.0 MHz (`CLKDIV = 6`), 1-bit polled FIFO** (`HWFC_EN = 0` to avoid STM32F407 errata ES0182).
- Uses `"SDOK"` (`0x53444F4B`) init magic in `sd_state` so uninitialized SRAM cannot falsely appear initialized, and respects STM32F407 `SDIO_DCTRL` clock-domain synchronization rules (avoiding back-to-back writes to `SDIO_DCTRL`).
- Exports `sd_init`, `sd_read_sector`, `sd_write_sector`, and `sd_get_info` (with weak fallback stubs in `kernel/src/forth_sd.inc` for boards without SDIO hardware).

---

## 2. Forth Words (`kernel/src/forth_sd.inc`)
- `SD-INIT ( -- ior )` — initializes microSD card via SDIO (`0` = OK).
- `SD-READ ( addr lba -- ior )` — reads 512-byte sector `lba` into `addr`.
- `SD-WRITE ( addr lba -- ior )` — writes 512-byte sector from `addr` to `lba` and waits for card `TRAN` state via `CMD13`.
- `SD-INFO ( -- )` — prints card type (`SDHC/SDXC` or `SDSC`), `RCA`, total sectors, and capacity in MB.
- `SD-PROBE ( -- )` — 100% read-only disk/partition inspector detecting MBR (`0x55AA`, all 4 entries), GPT (`EFI PART` at LBA 1), and BSD disklabels (`0x82564557` at LBA 1 or `slice_start + 1` for `0xA5`/`0xA6`/`0xA9` slices).

---

## 3. Live Hardware Verification (Olimex STM32-E407)
- `pio run -e nucleo_g474re -e olimex_e407`: **SUCCESS** (0 warnings, 0 errors).
- `python3 tests/test_sd_probe.py --port /dev/ttyUSB0`: **ALL PASS**.
- Live `SD-PROBE` output on the inserted microSD card:
  ```text
  SD: SDHC/SDXC RCA=EB08 7741440 sectors (3780 MB)
  LBA0: 0x55AA valid
    P1 type=A5 start=63 len=7727202 3773 MB
  ```
