# Worklog: Design Plan for Olimex STM32-E407 SDIO microSD + BLOCK Word Set

- **Date**: 2026-12-03
- **Time**: 03:15 MST
- **Agent**: Antigravity Assistant
- **User**: beattidp
- **Branch**: `main`

---

## 1. Objective
Verify the Olimex STM32-E407 microSD SDIO hardware wiring and PLL clock configuration, and draft a complete design plan for a pure-assembly STM32F407 SDIO microSD driver and 100% Forth 2012 `BLOCK` + `BLOCK-EXT` word sets.

---

## 2. Hardware Findings
- Verified `boards/olimex_e407/src/boot_olimex_e407.S` already configures `PLLQ = 7` → **48.0 MHz `SDIO48CK`** and enables `GPIOC`/`GPIOD` clocks.
- Verified Olimex STM32-E407 microSD pinout: `PC8`–`PC11` (`SDIO_D0`–`D3`), `PC12` (`SDIO_CK`), `PD2` (`SDIO_CMD`) on AF12, direct 3.3V power, no external mechanical CD pin.
- Designed 1-bit polled-FIFO SDIO driver @ 6.0 MHz (`CLKDIV = 6`, `HWFC_EN = 0`) to avoid STM32F407 errata ES0182 while maintaining zero FIFO underrun/overrun risk (~1.3 ms per 1024-byte Forth block).
- Designed a portable 4 × 1024-byte LRU block cache at `0x20016000`–`0x20016FFF` (with 64-byte descriptors at `0x20015FC0`) and configurable `BLOCK-OFFSET` (with read-only `SD-INFO` MBR check before writing).

---

## 3. Deliverables Created
- Created [2026-12-03_e407_sdio_block_plan.md](file:///home/beattidp/Documents/antigravity/forth-cortex-m4/doc/plans/2026-12-03_e407_sdio_block_plan.md).
