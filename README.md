# forth-cortex-m4

Pure-assembly **CamelForth 32-bit Direct-Threaded Code (DTC)** kernel for ARM Cortex-M4 microcontrollers, featuring zero-C bare-metal boot, RAM compilation with Thumb-2 trampolines, and a persistent **Flash Extended Dictionary** with writable flashed variables.

## Supported Hardware Platforms

| Board | MCU | Frequency | Firmware Size | Console Port | Debug / Upload | Board Directory |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **ST Nucleo-G474RE** | STM32G474RET6 | 170 MHz | 12.3 KB (2.4%) | LPUART1 (`PA2`/`PA3`) @ 115200 | ST-LINK V3E (OpenOCD) | [`boards/nucleo_g474re/`](boards/nucleo_g474re/) |
| **Olimex STM32-E407** | STM32F407ZGT6 | 168 MHz | 12.3 KB (1.2%) | USART3 (`PD8`/`PD9`) @ 115200 | Segger J-Link (JTAG) | [`boards/olimex_e407/`](boards/olimex_e407/) |

## Key Features
- **Pure Thumb-2 Assembly Boot & Kernel**: Zero C runtime or HAL overhead; ~12.3 KB total Flash footprint.
- **32-bit Direct-Threaded VM**: Full ANS-inspired CamelForth core with control structures (`IF/ELSE/THEN`, `BEGIN/WHILE/REPEAT/UNTIL`, `DO/LOOP/+LOOP/LEAVE`, `CASE/OF/ENDOF/ENDCASE`), `CREATE ... DOES>`, and interactive RAM compilation.
- **Persistent Flash Extended Dictionary (`0x08010000`, 64 KB)**:
  - `FLASH-SAVE`: Relocates compiled RAM words into on-chip Flash (supports multiple incremental saves via erase-and-reprogram).
  - `FLASH-RESET`: Erases the extended dictionary and restores the original ROM dictionary end.
  - `FLASH-INFO`: Displays Flash dictionary usage and writable variable SRAM (`VDP`) allocation.
  - **Writable Flashed Variables**: `VARIABLE` and `VARIABLE ... ALLOT` arrays remain writable in SRAM (`0x20018000+`) after `FLASH-SAVE` and across hardware resets.

## Building & Flashing

```bash
# Build all boards
pio run

# Upload to ST Nucleo-G474RE
pio run -e nucleo_g474re -t upload
pio device monitor -p /dev/ttyACM0 -b 115200

# Upload to Olimex STM32-E407
pio run -e olimex_e407 -t upload
pio device monitor -p /dev/ttyUSB0 -b 115200
```

## Interactive Forth REPL

```forth
CamelForth Cortex-M4 v1.0 (STM32G474 DTC 32-bit)
Type WORDS to list words
 ok
VARIABLE COUNTER
: INC 1 COUNTER +! ;
FLASH-SAVE
Flash saved. Flash dict: 104 / 65536 bytes, VDP=4 bytes
 ok
INC COUNTER @ . CR
1
 ok
```

## Testing

```bash
python3 tests/test_nucleo_g474re.py
python3 tests/test_olimex_e407.py
python3 tests/test_flash_dict.py --board g474 --port /dev/ttyACM0
python3 tests/test_flash_dict.py --board e407 --port /dev/ttyUSB0
```

## Documentation
- [Technical Specification](doc/specification.md)
- [User Manual](doc/user-manual.md)
- [Persistent Flash Extended Dictionary Reference](doc/features/08_flash_extended_dictionary.md)
- [Multi-Board Architecture](doc/features/multi_board_architecture.md)
- [Pure Assembly Boot](doc/features/pure_assembly_boot.md)

---

### Credit where Credit is Due:
The code for this application was developed with [Google Antigravity](http://antigravity.google/).  _Thank you!_
