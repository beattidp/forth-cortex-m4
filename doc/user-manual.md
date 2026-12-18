# User Manual — `forth-cortex-m4`

This guide covers building, flashing, connecting to, and programming the CamelForth 32-bit Direct-Threaded Forth system on **ST Nucleo-G474RE** and **Olimex STM32-E407**.

---

## 1. Prerequisites

- **PlatformIO Core** (`pio`) with the `ststm32` platform installed
- **Python 3** with `pyserial` (for automated hardware tests: `pip install -r requirements.txt`)
- **Hardware**:
  - **ST Nucleo-G474RE**: Connected via USB (integrated ST-LINK V3E provides both flashing and Virtual COM Port `/dev/ttyACM0`)
  - **Olimex STM32-E407**: Connected via Segger J-Link (JTAG) for flashing and a 3.3 V USB-to-TTL serial adapter on `USART3` (`PD8` TX / `PD9` RX, typically `/dev/ttyUSB0` or `/dev/ttyUSB1`)

---

## 2. Building & Flashing

From the repository root:

```bash
# Build firmware for both boards
pio run

# Upload to ST Nucleo-G474RE (ST-LINK / OpenOCD)
pio run -e nucleo_g474re -t upload

# Upload to Olimex STM32-E407 (Segger J-Link JTAG)
pio run -e olimex_e407 -t upload
```

---

## 3. Connecting to the Interactive REPL

Open a serial terminal at **115200 baud, 8N1, no flow control**:

```bash
# Nucleo-G474RE
pio device monitor -p /dev/ttyACM0 -b 115200

# Olimex STM32-E407 (check /dev/ttyUSB0 or /dev/ttyUSB1)
pio device monitor -p /dev/ttyUSB0 -b 115200
```

Press **Enter** (or type `COLD`) to see the startup banner:

```text
CamelForth Cortex-M4 v1.0 (STM32G474 DTC 32-bit)
Type WORDS to list words
 ok
```

---

## 4. Forth Quick Start

### Arithmetic & Stack Operations
```forth
10 25 + . CR           \ prints: 35
HEX 255 . DECIMAL CR   \ prints: FF
1 2 3 ROT . . . CR     \ prints: 1 3 2
```

### Defining Words, Loops, Constants, and Variables
```forth
42 CONSTANT ANSWER
VARIABLE COUNTER
: INC ( -- ) 1 COUNTER +! ;
: SUMN ( n -- sum ) 0 SWAP 1+ 1 DO I + LOOP ;
: GREET ( -- ) ." Hello Cortex-M4!" CR ;

10 SUMN . CR           \ prints: 55
INC COUNTER @ . CR     \ prints: 1
GREET                  \ prints: Hello Cortex-M4!
```

### Inspecting the Dictionary
```forth
WORDS                  \ Lists all RAM, Flash-extended, and ROM words
```

---

## 5. Persistent Flash Extended Dictionary

Words compiled interactively live in SRAM (`0x20002000+`) and are lost on reset unless saved to on-chip Flash (`0x08010000`–`0x0801FFFF`, 64 KB).

### Flash Dictionary Words
| Word | Stack Effect | Description |
| :--- | :--- | :--- |
| `FLASH-SAVE` | `( -- )` | Relocates all current RAM words into Flash (appending to any existing Flash extended dictionary), resets RAM `DP`, and prints usage. |
| `FLASH-INFO` | `( -- )` | Displays Flash dictionary bytes used (out of 65,536) and writable variable SRAM (`VDP`) bytes allocated. |
| `FLASH-RESET` | `( -- )` | Erases the 64 KB Flash extended dictionary and restores the original ROM dictionary end (`LATEST`, `DP`, `VDP`). |

### Example: Incremental Saving & Writable Variables
```forth
\ Check initial Flash status
FLASH-INFO
\ -> Flash dict: empty (0 / 65536 bytes)

\ 1. Define words and a writable variable in RAM
42 CONSTANT ANSWER
VARIABLE COUNTER
100 COUNTER !
: INC 1 COUNTER +! ;

\ 2. Save to Flash
FLASH-SAVE
\ -> Flash saved. Flash dict: 136 / 65536 bytes, VDP=4 bytes

\ Live variable value is preserved immediately:
INC COUNTER @ . CR      \ prints: 101

\ 3. Define more words (and arrays) referencing previously flashed words
VARIABLE BUF 16 ALLOT
: INC2 INC INC ;

\ 4. Save again (erases & reprograms with both batches combined)
FLASH-SAVE
\ -> Flash saved. Flash dict: 224 / 65536 bytes, VDP=24 bytes
```

After a **hardware reset or power cycle**:
- All saved words (`ANSWER`, `COUNTER`, `INC`, `BUF`, `INC2`) are immediately available in the dictionary.
- Flashed `VARIABLE`s and `VARIABLE ... ALLOT` arrays are automatically zero-initialized in writable SRAM (`0x20018000+`) on cold boot and remain 100% writable (`777 COUNTER ! COUNTER @ .` prints `777`).

### Restoring the Original ROM Dictionary
```forth
FLASH-RESET
\ -> Flash dictionary reset
```
All user words in Flash are erased and `LATEST` returns to the end of the built-in ROM kernel.

### Notes & Limits
- Maximum Flash extended dictionary size: **64 KB** (`0x08010000`–`0x0801FFFF`).
- Maximum writable flashed variable storage (`VDP`): **24 KB** (`0x20018000`–`0x2001DFFF`).
- Maximum words relocated in a single `FLASH-SAVE` call: **256** (you may call `FLASH-SAVE` multiple times).
- If you reflash a newly built kernel firmware whose `ROM_LATEST` changed, `forth_cold` automatically ignores any stale Flash dictionary to prevent invalid ROM jumps; run `FLASH-RESET` to erase it cleanly.

---

## 6. Running Automated Hardware Tests

```bash
# Core regression suites (arithmetic, loops, Sieve of Eratosthenes)
python3 tests/test_nucleo_g474re.py
python3 tests/test_olimex_e407.py

# End-to-end Flash extended dictionary tests (includes real MCU hardware resets)
python3 tests/test_flash_dict.py --board g474 --port /dev/ttyACM0
python3 tests/test_flash_dict.py --board e407 --port /dev/ttyUSB0

# Forth 2012 SEARCH + LOCALS hardware tests (includes FLASH-SAVE + reset)
python3 tests/test_search_locals.py --board e407 --port /dev/ttyUSB0

# 100% CORE + EXCEPTION hardware tests
python3 tests/test_core_exception.py --port /dev/ttyUSB0

# Olimex STM32-E407 microSD SDIO probe, BLOCK/BLOCK-EXT, & VT100 Editor tests
python3 tests/test_sd_probe.py --port /dev/ttyUSB0
python3 tests/test_sd_block.py --port /dev/ttyUSB0
python3 tests/test_editor.py --port /dev/ttyUSB0

# Hardware FPv4-SP FLOAT word set tests (works on P407, E407, or G474)
python3 tests/test_float.py --board p407 --port /dev/ttyUSB2
```

---

## 6b. Build-Time Word-Set Flags & VT100 Block Editor (`EDIT`)

Optional word sets can be omitted per board via `-D` flags in `platformio.ini`:
- `ENABLE_FLASH_DICT` (default `1`)
- `ENABLE_LOCALS` (default `1`)
- `ENABLE_FLOAT` (default `1`)
- `ENABLE_DOUBLE` (default `1`)
- `ENABLE_STRING` (default `1`)
- `ENABLE_TOOLS` (default `1`)
- `ENABLE_MEMORY` (default `1`)
- `ENABLE_XCHAR` (default `1`)
- `ENABLE_FILE` (defaults to `ENABLE_SD`; `1` on E407/P407, `0` on Nucleo-G474RE)
- `ENABLE_FACILITY_EXT` (default `1`)
- `ENABLE_SD` (`1` on `olimex_e407` / `olimex_p407`, `0` on `nucleo_g474re`)
- `ENABLE_BLOCK` (defaults to `ENABLE_SD`; omitting reclaims ~4 KB Flash + 4 KB SRAM)
- `ENABLE_EDITOR` (defaults to `ENABLE_BLOCK`)

### Interactive Block Editor (`EDIT`, `WIPE`, `PAGE`, `AT-XY`)
```forth
20 EDIT
```
Keys inside `EDIT`: Arrow keys (`ESC[A/B/C/D`), printable ASCII overwrite, `Backspace`, `Enter` (next line), `Ctrl-S` (save to microSD), `Ctrl-W` (wipe block), `Ctrl-N`/`Ctrl-P` (next/prev block), `Ctrl-L` (redraw), `Ctrl-Q` (quit to REPL).

---

## 6a. Search-Order (`SEARCH`) & Locals (`LOCALS`) Quick Reference

### Wordlists & Vocabularies (`SEARCH` / `SEARCH-EXT`)
```forth
VOCABULARY GPIO
ALSO GPIO DEFINITIONS
: LED-ON  ... ;
ONLY FORTH DEFINITIONS

ALSO GPIO LED-ON PREVIOUS
ORDER
```
Supported words: `FORTH-WORDLIST`, `WORDLIST`, `GET-CURRENT`, `SET-CURRENT`, `DEFINITIONS`, `GET-ORDER`, `SET-ORDER`, `SEARCH-WORDLIST`, `FIND`, `ALSO`, `FORTH`, `ONLY`, `ORDER`, `PREVIOUS`, `VOCABULARY`.

### Local Variables (`LOCALS` / `LOCALS-EXT` + `TO`)
```forth
\ Forth 2012 {: init-args | zero-init-locals -- output-comment :}
: MAC {: a b c | tmp -- r :}
  a b * TO tmp
  tmp c + ;
6 7 10 MAC .  \ -> 52

\ ANS 94 LOCALS| (first named receives TOS)
: PACK LOCALS| lo hi | hi 10 * lo + ;
7 5 PACK .    \ -> 75
```
Words using locals can freely use `DO`/`LOOP`/`>R`/`R>`, early `EXIT`, recursion, and `FLASH-SAVE`.

## 6c. ANS Forth 94 & Forth 2012 Standards Compliance

You can query supported word sets at runtime using `ENVIRONMENT?` (e.g., `: Q S" BLOCK" ENVIRONMENT? . . ; Q`):

| Word Set | Base | Extension | Notes |
| :--- | :---: | :---: | :--- |
| **`CORE`** (ANS 94 & Forth 2012) | **133 / 133 (100%)** | **49 / 49 (100%)** | Full `CORE` + `CORE-EXT` + Forth 2012 `#`/`$`/`%`/`'c'` prefixes |
| **`EXCEPTION`** | **2 / 2 (100%)** | **2 / 2 (100%)** | `CATCH`, `THROW`, `ABORT`, `ABORT"` |
| **`SEARCH`** | **9 / 9 (100%)** | **5 / 5 (100%)** | Full search-order word set + `VOCABULARY` |
| **`LOCALS`** | **1 / 1 (100%)** | **2 / 2 (100%)** | `(LOCAL)`, `LOCALS\|`, `{: ... :}`, `TO` (`ENABLE_LOCALS`) |
| **`BLOCK`** | **8 / 8 (100%)** | **6 / 6 (100%)** | Enabled on `olimex_e407` & `olimex_p407` (`ENABLE_BLOCK=1`) |
| **`FACILITY`** | **3 / 3 (100%)** | **37 / 37 (100%)** | `AT-XY`, `KEY?`, `PAGE`, structures, `MS`, `TIME&DATE`, `EMIT?`, VT100 `EKEY` + 25 `K-*` (`ENABLE_FACILITY_EXT=1`) |
| **`FLOAT`** | **31 / 31 (100%)** | 17 / 48 (35%) | Hardware `FPv4-SP` `binary32` (`ENABLE_FLOAT=1`) |
| **`DOUBLE`** | **20 / 20 (100%)** | **3 / 3 (100%)** | 64-bit double-cell arithmetic, 96-bit `M*/`, trailing-`.` literals, `2VALUE`+`TO` (`ENABLE_DOUBLE=1`) |
| **`STRING`** | **8 / 8 (100%)** | **3 / 3 (100%)** | `-TRAILING`, `BLANK`, `COMPARE`, `SEARCH`, `SLITERAL`, `REPLACES`, `SUBSTITUTE`, `UNESCAPE` (`ENABLE_STRING=1`) |
| **`TOOLS`** | **5 / 5 (100%)** | 18 / 22 (82%) | `.S`, `?`, `DUMP`, `SEE`, `WORDS` + all non-assembler `TOOLS-EXT` (`[IF]`/`[ELSE]`/`[THEN]`, `SYNONYM`, `FORGET`, `N>R`/`NR>`, `TRAVERSE-WORDLIST`, etc.; `ENABLE_TOOLS=1`) |
| **`MEMORY`** | **3 / 3 (100%)** | — | `ALLOCATE`, `FREE`, `RESIZE` over 16 KB coalescing heap (`ENABLE_MEMORY=1`) |
| **`XCHAR`** (Forth 2012) | **10 / 10 (100%)** | **11 / 11 (100%)** | Complete UTF-8 Unicode word set (`ENABLE_XCHAR=1`) |
| **`FILE`** | **21 / 21 (100%)** | **8 / 8 (100%)** | Pure-assembly FAT32 on microSD (`ENABLE_FILE=1` on E407/P407; `FAT-MOUNT`, `FAT-FORMAT`, `DIR`, `INCLUDED`, `REQUIRE`, `S\"`) |

## 6d. Custom & Non-Standard Commands — Examples

### RAM Checkpointing with `GILD` and `EMPTY` (SwiftForth-Style)
Use `GILD` to protect loaded libraries or utility words in RAM while iteratively prototyping new words, then run `EMPTY` to discard everything defined after `GILD` (without affecting `FLASH-SAVE`d words):
```forth
: HELPER  DUP * ;
GILD                 \ Protect HELPER from future EMPTY calls

: EXPERIMENT  HELPER 1+ ;
5 EXPERIMENT .       \ -> 26
EMPTY                \ Removes EXPERIMENT; HELPER stays defined!
5 HELPER .           \ -> 25
```
If `GILD` has not been called yet, `EMPTY` rolls back all transient RAM definitions to the clean post-boot / post-`FLASH-SAVE` state.

### FAT32 File Workflow & `INCLUDE` / `REQUIRE` (Olimex E407 & P407)
```forth
FAT-MOUNT .          \ 0 = mounted (or run FAT-FORMAT . on a blank card)
DIR                  \ List 8.3 files in root directory

\ Write a Forth source file to microSD
VARIABLE FID
S" MATH.FTH" R/W CREATE-FILE THROW FID !
S" : CUBE  DUP DUP * * ;" FID @ WRITE-LINE THROW
FID @ CLOSE-FILE THROW

\ Load and execute directly from microSD
REQUIRE MATH.FTH     \ Loads once; subsequent REQUIRE MATH.FTH is a no-op
4 CUBE .             \ -> 64
```

### Structures (`FACILITY-EXT`) & Forth 2012 Prefixes (`CORE-EXT`)
```forth
BEGIN-STRUCTURE SENSOR
  FIELD:  S.ID
  FIELD:  S.TEMP
  CFIELD: S.FLAGS
END-STRUCTURE

CREATE DEV0 SENSOR ALLOT
$1A  DEV0 S.ID !     \ Hex prefix ($)
#25  DEV0 S.TEMP !   \ Decimal prefix (#)
%101 DEV0 S.FLAGS C! \ Binary prefix (%)
'A'  EMIT            \ Character literal -> A
```

See [`doc/specification.md`](specification.md#7-custom-platform--non-standard-extensions-reference) for the complete reference table of all custom and platform words.

---

## 7. Troubleshooting

- **No output on serial port**: Verify baud rate is `115200` (8N1) and check `ls /dev/ttyACM* /dev/ttyUSB*` to confirm the enumerated port. Press **Enter** to trigger an `ok` prompt.
- **ST-LINK upload fails on Nucleo-G474RE**: Root `platformio.ini` configures `reset_config srst_only connect_assert_srst` for reliable attachment. If a previous session left OpenOCD running, terminate it and retry `pio run -e nucleo_g474re -t upload`.
- **`Flash save error: 2`**: The 64 KB Flash dictionary or SRAM staging buffer is full; run `FLASH-INFO` to inspect usage or `FLASH-RESET` to clear space.
- **`Flash save error: 4`**: The 24 KB writable `VDP` variable SRAM area is full.
