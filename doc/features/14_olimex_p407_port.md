# Feature 14: Olimex STM32-P407 Board Port (`boards/olimex_p407/`)

- **Date**: 2026-12-03
- **Target Hardware**: Olimex STM32-P407 (`STM32F407ZGT6`, 25 MHz HSE → 168 MHz SYSCLK, 1 MB Flash, 196 KB RAM, `RS232_1` DCE DB9, Mini SD/MMC SDIO slot, J-Link Plus)
- **Firmware Size**: `25,208 B` Flash, `44 B` `.bss` (100% pure assembly, zero C runtime)

---

## 1. Hardware Configuration (`boards/olimex_p407/src/boot_olimex_p407.S`)
- **PLL (25 MHz HSE)**: `PLLM = 25`, `PLLN = 336`, `PLLP = 2` → **168 MHz SYSCLK**, `PLLQ = 7` → **48.0 MHz `SDIO48CK`** (`RCC_PLLCFGR = 0x07405419`).
- **Console UART (`RS232_1`, DCE female DB9)**:
  - `USART6` (`0x40011400`, APB2 @ 84 MHz, `BRR = 0x02D9` → 115,226 baud, 0.02% error).
  - **Asymmetric GPIO wiring** per `STM32-P407.pdf`: **`PC6` (`USART6_TX`, AF8)** and **`PG9` (`USART6_RX`, AF8)**.
  - DB9 wired as **DCE** (Pin 2 = `T1OUT`, Pin 3 = `R1IN`, Pin 5 = `GND` — straight-through cable to PC/USB-RS232).
- **Status LED**: `STAT1` on `PE2` (Output PP).
- **Flash IAP & SDIO**: Reuses STM32F407 Sector 4 (`0x08010000`, 64 KB) Flash IAP and shared `boards/olimex_e407/src/sdio_e407.S` (`PC8`–`PC12`, `PD2` AF12).
- **Cold Banner**: `CamelForth Cortex-M4 v1.0 (STM32-P407 DTC 32-bit)`.

---

## 2. Verification on Live STM32-P407 (`/dev/ttyUSB2`, J-Link Plus)
- `pio run` (all 3 targets: `nucleo_g474re`, `olimex_e407`, `olimex_p407`): **3/3 SUCCESS**.
- `pio run -e olimex_p407 -t upload`: flashed cleanly via J-Link Plus.
- `python3 tests/test_core_exception.py --port /dev/ttyUSB2`: **34/34 PASS**.
- `python3 tests/test_search_locals.py --port /dev/ttyUSB2 --board e407`: **47/47 PASS** (including `FLASH-SAVE` + J-Link hardware reset persistence).
