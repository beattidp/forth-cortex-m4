# forth-cortex-m4

Pure-assembly **CamelForth 32-bit Direct-Threaded Code (DTC)** kernel for ARM Cortex-M4 microcontrollers, featuring zero-C bare-metal boot, RAM compilation with Thumb-2 trampolines, and a persistent **Flash Extended Dictionary** with writable flashed variables.

## Supported Hardware Platforms

| Board | MCU | Frequency | Firmware Size | Console Port | Debug / Upload | Board Directory |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **ST Nucleo-G474RE** | STM32G474RET6 | 170 MHz | 34.9 KB (6.8%) | LPUART1 (`PA2`/`PA3`) @ 115200 | ST-LINK V3E (OpenOCD) | [`boards/nucleo_g474re/`](boards/nucleo_g474re/) |
| **Olimex STM32-E407** | STM32F407ZGT6 | 168 MHz | 48.4 KB (4.7%) | USART3 (`PD8`/`PD9`) @ 115200 | Segger J-Link (JTAG) | [`boards/olimex_e407/`](boards/olimex_e407/) |
| **Olimex STM32-P407** | STM32F407ZGT6 | 168 MHz | 48.4 KB (4.7%) | USART3 / `RS232_2` (`PD8`/`PD9`) or USART6 / `RS232_1` (`PC6`/`PG9`) @ 115200 | Segger J-Link (JTAG) | [`boards/olimex_p407/`](boards/olimex_p407/) |

## Standards Compliance (ANS Forth 94 / ISO/IEC 15145:1997 & Forth 2012)

Full E407/P407 builds contain **542 ROM words** with **all 13 of 13 ANS Forth 94 / Forth 2012 Base word sets at 100%** and **11 of 13 word sets at 100% Extension**, plus SwiftForth-style `GILD`/`EMPTY`, Flash persistence, microSD/FAT32, and VT100 block editor extensions (documented in [`doc/specification.md`](doc/specification.md#7-custom-platform--non-standard-extensions-reference) and [`doc/user-manual.md`](doc/user-manual.md)). Optional word sets can be omitted per board via `-D ENABLE_*` flags in `platformio.ini` (e.g., `ENABLE_SD=0`, `ENABLE_BLOCK=0`, `ENABLE_FILE=0` on Nucleo-G474RE).

| Word Set | Base | Extension | Status / Build Flag |
| :--- | :---: | :---: | :--- |
| **`CORE`** (ANS 94 & Forth 2012) | **133 / 133 (100%)** | **49 / 49 (100%)** | Complete `CORE` + `CORE-EXT` + Forth 2012 `#`/`$`/`%`/`'c'` literal prefixes (uppercase `FIND`) |
| **`EXCEPTION`** | **2 / 2 (100%)** | **2 / 2 (100%)** | Complete (`CATCH`, `THROW`, `ABORT`, `ABORT"`); unwinds `LOCSP` cleanly |
| **`SEARCH`** | **9 / 9 (100%)** | **5 / 5 (100%)** | Complete + `VOCABULARY` (16-deep search order) |
| **`LOCALS`** | **1 / 1 (100%)** | **2 / 2 (100%)** | Complete (`(LOCAL)`, `LOCALS\|`, Forth 2012 `{: ... :}`, `TO`); `-D ENABLE_LOCALS` |
| **`BLOCK`** | **8 / 8 (100%)** | **6 / 6 (100%)** | Complete (4 KB LRU cache over SDIO microSD, vectored `'BLK-READ`/`'BLK-WRITE`); `-D ENABLE_BLOCK` |
| **`FACILITY`** | **3 / 3 (100%)** | **37 / 37 (100%)** | Complete (`AT-XY`, `KEY?`, `PAGE`, `BEGIN-STRUCTURE`/`FIELD:`/`CFIELD:`/`+FIELD`/`END-STRUCTURE`, `MS`, `EMIT?`, `TIME&DATE`, `EKEY`/`EKEY?`/`EKEY>CHAR`/`EKEY>FKEY`, all 25 `K-*`); `-D ENABLE_FACILITY_EXT` |
| **`TOOLS`** | **5 / 5 (100%)** | 18 / 22 (82%) | Complete base (`.S`, `?`, `DUMP`, `SEE`, `WORDS`) + all non-assembler ext (`AHEAD`, `CS-PICK`, `CS-ROLL`, `FORGET`, `N>R`, `NR>`, `NAME>*`, `SYNONYM`, `TRAVERSE-WORDLIST`, `[IF]`/`[ELSE]`/`[THEN]`/`[DEFINED]`/`[UNDEFINED]`); `-D ENABLE_TOOLS` |
| **`STRING`** | **8 / 8 (100%)** | **3 / 3 (100%)** | Complete (`-TRAILING`, `/STRING`, `BLANK`, `CMOVE`, `CMOVE>`, `COMPARE`, `SEARCH`, `SLITERAL`, `REPLACES`, `SUBSTITUTE`, `UNESCAPE`); `-D ENABLE_STRING` |
| **`DOUBLE`** | **20 / 20 (100%)** | **3 / 3 (100%)** | Complete 64-bit signed/unsigned double arithmetic, 96-bit `M*/`, trailing-`.` literals, `2LITERAL`, `2VALUE`+`TO`, `2ROT`, `DU<`; `-D ENABLE_DOUBLE` |
| **`FILE`** | **21 / 21 (100%)** | **8 / 8 (100%)** | Complete FAT32 filesystem over microSD (`OPEN-FILE`, `CREATE-FILE`, `READ-LINE`, `WRITE-LINE`, `INCLUDED`, `INCLUDE`, `REQUIRE`, `REQUIRED`, `S\"`, `FAT-MOUNT`, `FAT-FORMAT`, `DIR`); `-D ENABLE_FILE` (Olimex boards) |
| **`FLOAT`** | **31 / 31 (100%)** | 17 / 48 (35%) | Hardware `FPv4-SP` IEEE-754 `binary32` (256-deep `F:` stack, `FSQRT`, `FABS`, `FTRUNC`, `F~`, `F.`/`FS.`/`FE.`); `-D ENABLE_FLOAT` |
| **`MEMORY`** | **3 / 3 (100%)** | — | Complete (`ALLOCATE`, `FREE`, `RESIZE` over 16 KB coalescing SRAM heap `0x20012000`–`0x20015FBF`); `-D ENABLE_MEMORY` |
| **`XCHAR`** (Forth 2012) | **10 / 10 (100%)** | **11 / 11 (100%)** | Complete UTF-8 Unicode (`X-SIZE`, `XC!+`, `XC!+?`, `XC,`, `XC-SIZE`, `XC@+`, `XCHAR+`, `XCHAR-`, `XEMIT`, `XKEY`, `XKEY?`, `XHOLD`, `XC-WIDTH`, `X-WIDTH`, `+X/STRING`, `X\STRING-`, `-TRAILING-GARBAGE`, `EKEY>XCHAR`, `PARSE`); `-D ENABLE_XCHAR` |

## Key Features
- **Pure Thumb-2 Assembly Boot & Kernel**: Zero C runtime or HAL overhead; 34.5–48.1 KB total Flash footprint with build-time `-D ENABLE_*` word-set selection.
- **32-bit Direct-Threaded VM**: **13 of 13 ANS Forth 94 / Forth 2012 base word sets at 100%** and **11 of 13 extension word sets at 100%** (`CORE`+`EXT`, `EXCEPTION`+`EXT`, `SEARCH`+`EXT`, `LOCALS`+`EXT`, `BLOCK`+`EXT`, `DOUBLE`+`EXT`, `STRING`+`EXT`, `MEMORY`, `XCHAR`+`EXT`, `FILE`+`EXT`, `FACILITY`+`EXT`, plus `FLOAT` base and `TOOLS` base + 18/22 `TOOLS-EXT`).
- **Persistent Flash Extended Dictionary (`0x08010000`, 64 KB)**:
  - `FLASH-SAVE`, `FLASH-RESET`, `FLASH-INFO`, writable SRAM-backed flashed variables (`VDP`), and full relocation of words using `LOCALS`.
- **microSD (SDIO) & VT100 Block Editor (STM32-E407 / STM32-P407)**:
  - Pure-assembly STM32F407 SDIO driver (`SD-INIT`, `SD-READ`, `SD-WRITE`, `SD-INFO`), read-only `SD-PROBE` (MBR, GPT, BSD disklabel), 4 KB LRU `BLOCK`/`BLOCK-EXT` cache, and full-screen VT100 16×64 `EDIT` / `WIPE`.

## Building & Flashing

```bash
# Build all boards
pio run

# Upload to ST Nucleo-G474RE
pio run -e nucleo_g474re -t upload
pio device monitor -p /dev/ttyACM0 -b 115200

# Upload to Olimex STM32-E407 / STM32-P407
pio run -e olimex_e407 -t upload
pio run -e olimex_p407 -t upload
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
python3 tests/test_float.py --board p407 --port /dev/ttyUSB0
python3 tests/test_double.py --board p407 --port /dev/ttyUSB0
python3 tests/test_string.py --board p407 --port /dev/ttyUSB0
python3 tests/test_tools.py --board p407 --port /dev/ttyUSB0
python3 tests/test_memory_xchar.py --board p407 --port /dev/ttyUSB0
python3 tests/test_file.py --port /dev/ttyUSB1
python3 tests/test_core_ext.py --port /dev/ttyUSB1
python3 tests/test_facility_ext.py --port /dev/ttyUSB1
```

## Documentation
- [Technical Specification](doc/specification.md)
- [User Manual](doc/user-manual.md)
- [Persistent Flash Extended Dictionary Reference](doc/features/08_flash_extended_dictionary.md)
- [Hardware FPv4-SP FLOAT Word Set](doc/features/15_float_fpv4.md)
- [DOUBLE & DOUBLE-EXT Word Sets](doc/features/16_double_wordset.md)
- [STRING & STRING-EXT Word Sets](doc/features/17_string_wordset.md)
- [TOOLS & TOOLS-EXT Word Sets](doc/features/18_tools_wordset.md)
- [MEMORY & XCHAR Word Sets](doc/features/19_memory_xchar_wordsets.md)
- [FILE & FILE-EXT over FAT32](doc/features/21_file_fat32.md)
- [CORE-EXT & FACILITY-EXT Word Sets](doc/features/22_core_ext_facility_ext.md)
- [Multi-Board Architecture](doc/features/multi_board_architecture.md)
- [Pure Assembly Boot](doc/features/pure_assembly_boot.md)

---

### Credit where Credit is Due:
The code for this application was developed with [Google Antigravity](http://antigravity.google/).  _Thank you!_
