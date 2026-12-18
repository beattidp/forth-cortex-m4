# Technical Specification — `forth-cortex-m4`

- **Project**: `forth-cortex-m4` (CamelForth 32-bit DTC for ARM Cortex-M4)
- **Version**: `v2.1-flash-dict`
- **Architecture**: ARMv7E-M (Cortex-M4F, Thumb-2), Direct-Threaded Code (DTC), 32-bit cells, 8-bit address units, pure assembly (zero C runtime)

---

## 1. Virtual Machine & Register Allocation

The Forth inner interpreter executes directly in Thumb-2 machine code using dedicated low ARM registers:

| Register | Alias | Role |
| :--- | :--- | :--- |
| `r0` | `tos` | Top of Parameter Stack (cached in register) |
| `r1` | `w` | Working register / current CFA (XT) |
| `r2`, `r3` | `t1`, `t2` | Scratch temporaries |
| `r4` | `f_ip` | Forth Instruction Pointer |
| `r5` | `psp` | Parameter Stack Pointer (full descending) |
| `r6` | `rsp` | Return Stack Pointer (full descending) |
| `r7` | `up` | User Area Base Pointer (`0x20001040`) |
| `sp` (`r13`) | `msp` | Hardware Main Stack Pointer (`0x20020000`, 8 KB) |

### Inner Interpreter (`NEXT`)
```assembly
ldr.w w, [f_ip], #4
bx    w
```
All Execution Tokens (XTs) are 4-byte-aligned Code Field Addresses with Thumb bit 0 set (`CFA | 1`).

---

## 2. Dictionary Entry Layout

ROM, RAM, and Flash Extended Dictionary entries share an identical 4-byte-aligned structure:

```text
Offset       Size        Field
LFA + 0      4 bytes     Link Field (LFA): pointer to previous word's NFA (0 = end)
LFA + 4      1 byte      Flags: 0 = normal, 1 = IMMEDIATE
NFA (LFA+5)  1 byte      Count byte: bits[6:0] = name length, bit[7] = HIDE flag
NFA + 1      len bytes   ASCII name characters (not null-terminated)
Padding      0..3 bytes  Aligned to 4-byte boundary
CFA          4 bytes     Code Field:
                           - Primitives (docode): inline Thumb-2 machine code
                           - High-level words: 32-bit Thumb-2 BL <action>
PFA (CFA+4)  variable    Parameter Field (threaded XTs, constant cell, or data)
```

- `NFA>LFA` = `NFA - 5`
- `NFA>CFA` = `ALIGN4(NFA + 1 + (count & 0x7F)) | 1`
- `>BODY` = `(XT & ~1) + 4`

### Action Routines & RAM Trampolines
Because SRAM (`0x20000000`) is 384 MB away from Flash (`0x08000000`)—exceeding Thumb-2 `BL`'s ±16 MB reach—words compiled in RAM emit a `BL` to a 40-byte trampoline table copied to `0x20001000` at boot:

| Trampoline Addr | Flash Target | Purpose |
| :--- | :--- | :--- |
| `0x20001000` | `docolon` | Colon definitions (`:`) |
| `0x20001008` | `docon` | Constants (`CONSTANT`) and flashed variable pointers |
| `0x20001010` | `dovar` / `docreate` | RAM variables (`VARIABLE`) and `CREATE` buffers |
| `0x20001018` | `douser` | User area variables (`USER`) |
| `0x20001020` | `dodoes` | `CREATE ... DOES>` runtime |

Each trampoline executes `ldr.w pc, [pc]; .long <target>` without altering `LR`, preserving `LR = PFA | 1`. Words relocated to the Flash Extended Dictionary at `0x08010000` are within 64–128 KB of the kernel and use direct Flash `BL` instructions without trampolines.

---

## 3. Memory Map

### SRAM Layout (128 KB: `0x20000000`–`0x2001FFFF`)
| Address Range | Size | Region |
| :--- | :--- | :--- |
| `0x20000000`–`0x200003FF` | 1 KB | Minimal `.bss` (28–44 B core + 768 B `STRING-EXT` substitution table when `ENABLE_STRING=1`) |
| `0x20000400`–`0x200007FF` | 1 KB | Hardware Floating-Point Stack (`FSP`, 256 × `binary32` floats, top `0x20000800`) |
| `0x20000800`–`0x20000BFF` | 1 KB | Compile-time Locals Name Table (16 × 32 B entries) |
| `0x20000C00`–`0x20000FFF` | 1 KB | Runtime Locals Stack (`LOCSP`, grows downward from `0x20001000`) |
| `0x20001000`–`0x2000103F` | 64 B | RAM Trampoline Table (40 bytes used) |
| `0x20001040`–`0x200010FF` | 192 B | User Area (`UP`), initialized from `uinit_data` |
| `0x20001100`–`0x200011FF` | 256 B | Terminal Input Buffer (`TIB`) |
| `0x20001200`–`0x200015FF` | 1 KB | Numeric `PAD` & `HOLD` buffer |
| `0x20001600`–`0x200017FF` | 512 B | Loop Leave Stack (`LP`) |
| `0x20001800` (top) | — | Parameter Stack (`PSP`, grows downward) |
| `0x20002000` (top) | — | Return Stack (`RSP`, grows downward) |
| `0x20002000`–`0x20011FFF` | 64 KB | RAM Dictionary (`DP`) & `FLASH-SAVE` Staging Buffer |
| `0x20012000`–`0x20015FBF` | 16 KB | Dynamic Heap (`ALLOCATE` / `FREE` / `RESIZE`, coalescing first-fit) |
| `0x20015FC0`–`0x20015FFF` | 64 B | 4-Slot Block Cache Descriptors (`blk_num`, `flags`, `age`, `buf_addr`) |
| `0x20016000`–`0x20016FFF` | 4 KB | 4 × 1024-byte Forth Block Buffers (`BLOCK`/`BUFFER`) |
| `0x20017000`–`0x20017FFF` | 4 KB | `FLASH-SAVE` Relocation Map / `SD-PROBE` Scratch Sectors |
| `0x20018000`–`0x2001CFFF` | 20 KB | Writable Flashed Variable Area (`VDP`) |
| `0x2001D000`–`0x2001DFFF` | 4 KB | FAT32 Volume, 4 File Descriptors, Sector/FAT Caches, `REFILL` & `REQUIRED` Buffers |
| `0x2001E000`–`0x2001FFFF` | 8 KB | Hardware Main Stack (`MSP`, top `0x20020000`) |

### User Area Slots (`UP = 0x20001040`)
| Slot | Offset | Name | Initial Value |
| :--- | :--- | :--- | :--- |
| 0 | `+0` | `U0` | `0` |
| 1 | `+4` | `>IN` | `0` |
| 2 | `+8` | `BASE` | `10` |
| 3 | `+12` | `STATE` | `0` |
| 4 | `+16` | `DP` | `0x20002000` |
| 5–6 | `+20..+24` | `'SOURCE` | `0, 0` |
| 7 | `+28` | `LATEST` | `ROM_LATEST` (or `EXT_LATEST` if Flash dict valid) |
| 8 | `+32` | `HP` | `0x20001200` |
| 9 | `+36` | `LP` | `0x20001600` |
| 10 | `+40` | `VDP` | `0x20018000` (or `EXT_VDP` if Flash dict valid) |
| 11 | `+44` | `CURRENT` | `0x2000105C` (`UP+28` = `FORTH-WORDLIST`) |
| 12 | `+48` | `ORDER#` | `1` |
| 13 | `+52` | `LASTNFA` | `ROM_LATEST` (or `EXT_LATEST` if Flash dict valid) |
| 14 | `+56` | `LOCSP` | `0x20001000` |
| 15 | `+60` | `LOCAL#` | `0` |
| 16–31 | `+64..+124` | `CONTEXT[0..15]` | `CONTEXT[0] = FORTH-WORDLIST`, rest `0` |
| 32 | `+128` | `HANDLER` | `0` (active `CATCH` exception frame on `RSP`) |
| 33 | `+132` | `BLK` | `0` (current block being interpreted; `0` = console/`EVALUATE`) |
| 34 | `+136` | `SCR` | `0` (most recently `LIST`ed block number) |
| 35 | `+140` | `CURBUF` | `0` (pointer to most recently referenced block cache descriptor) |
| 36 | `+144` | `BLKAGE` | `0` (monotonic LRU counter) |
| 37 | `+148` | `BLOCK-OFFSET` | `2048` (starting 512-byte SD LBA for Forth block 0) |
| 38 | `+152` | `'BLK-READ` | `(SD-BLK-READ)` XT `( addr blk -- ior )` (`ENABLE_BLOCK`) |
| 39 | `+156` | `'BLK-WRITE` | `(SD-BLK-WRITE)` XT `( addr blk -- ior )` (`ENABLE_BLOCK`) |
| 40 | `+160` | `ED-ROW` | `0` (VT100 block editor cursor row `0..15`, `ENABLE_EDITOR`) |
| 41 | `+164` | `ED-COL` | `0` (VT100 block editor cursor col `0..63`, `ENABLE_EDITOR`) |
| 42 | `+168` | `FSP` | `0x20000800` (hardware FP stack pointer, `ENABLE_FLOAT`) |
| 43 | `+172` | `FPREC` | `7` (FP display precision `1..16`, `ENABLE_FLOAT`) |

### Flash Layout
| Address Range | Size | Contents |
| :--- | :--- | :--- |
| `0x08000000`–`0x0800FFFF` | 64 KB | Vector Table, Pure-Assembly Boot/HAL, Forth Kernel (~12.3 KB used) |
| `0x08010000`–`0x0801FFFF` | 64 KB | Persistent Flash Extended Dictionary |

---

## 4. Persistent Flash Extended Dictionary Protocol

### Metadata Header (`0x08010000`, 24 bytes / 8-byte aligned)
| Offset | Size | Field | Description |
| :--- | :--- | :--- | :--- |
| `+0x00` | 4 | `MAGIC` | `0x464F5254` (`"FORT"`) |
| `+0x04` | 4 | `KERNEL_END` | Value of `ROM_LATEST` (invalidates stale dict if kernel rebuilt) |
| `+0x08` | 4 | `EXT_LATEST` | NFA of newest word in Flash extended dictionary |
| `+0x0C` | 4 | `EXT_END` | 8-byte-aligned end address of Flash dictionary |
| `+0x10` | 4 | `EXT_VDP` | Next free SRAM variable pointer (`>= 0x20018000`) |
| `+0x14` | 4 | `RESERVED` | `0x00000000` |

### Cold-Boot Discovery (`forth_cold`)
On reset, if `[0x08010000] == 0x464F5254` and `[0x08010004] == [ROM_LATEST]`, `forth_cold` restores `LATEST = EXT_LATEST`, `VDP = EXT_VDP`, and zeroes SRAM `[0x20018000 .. EXT_VDP)`.

### Relocation Rules (`FLASH-SAVE`)
1. Collects all RAM words `[0x20002000 .. DP)` in oldest-to-newest order (max 256 words per batch).
2. Copies any existing valid Flash extended dictionary into an SRAM staging buffer at `ALIGN8(DP)`.
3. Relocates each word:
   - **LFA**: Remaps RAM links to Flash NFAs; leaves ROM/prior-Flash links unchanged.
   - **CFA**: Re-encodes RAM trampoline `BL` to direct Flash `BL`.
   - **Writable `dovar` (`VARIABLE` / `VARIABLE ... ALLOT`)**: Allocates its RAM PFA size from `VDP` (`0x20018000+`), copies live RAM bytes to the SRAM slot, and emits `BL docon` + `.long vdp_slot` in Flash.
   - **Colon Threads**: Relocates RAM XTs, branch targets (`BRANCH`, `?BRANCH`, `(loop)`, `(+loop)`), inline `(DOES>)` `BL dodoes`, and exact `[']` RAM XTs; preserves `LIT` integers and `(S")` counted strings verbatim.
4. Erases required Flash pages/sector, programs the 8-byte-aligned staged image, flushes Flash caches, and resets `DP = 0x20002000`, `LATEST = EXT_LATEST`, `VDP = EXT_VDP`.

---

## 5. Target Hardware & Board HAL Contract

Each board provides a standalone assembly file (`boards/<board>/src/boot_<board>.S`) implementing:
- Vector table (`g_pfnVectors`) and `Reset_Handler` (FPU, clocks, Flash wait states/caches, LED, UART, branch to `forth_cold`).
- Console I/O: `forth_tx_char(r0)`, `forth_rx_ready() -> r0`, `forth_rx_char() -> r0`.
- Flash IAP: `flash_erase_dict(r0=byte_len) -> r0`, `flash_program_buf(r0=dst, r1=src, r2=len) -> r0`.

| Specification | ST Nucleo-G474RE | Olimex STM32-E407 | Olimex STM32-P407 |
| :--- | :--- | :--- | :--- |
| **MCU** | STM32G474RET6 (Cortex-M4F) | STM32F407ZGT6 (Cortex-M4F) | STM32F407ZGT6 (Cortex-M4F) |
| **System Clock** | 170 MHz (HSI16 + PLL, Range 1 Boost) | 168 MHz (12 MHz HSE + PLL, Scale 1) | 168 MHz (25 MHz HSE + PLL `M=25`, Scale 1) |
| **Flash Latency** | 4 WS + Prefetch + I/D-Cache | 5 WS + Prefetch + ART I/D-Cache | 5 WS + Prefetch + ART I/D-Cache |
| **Console UART** | LPUART1 (`PA2` TX / `PA3` RX, AF12), 115200 8N1 | USART3 (`PD8` TX / `PD9` RX, AF7), 115200 8N1 | USART6 / `RS232_1` (`PC6` TX / `PG9` RX, AF8, DCE), 115200 8N1 |
| **Status LED** | `PA5` (Green LD2, active HIGH) | `PC13` (Green LED, active LOW) | `PE2` (`STAT1`, active HIGH) |
| **Flash IAP (`0x08010000`)** | Runtime `DBANK` check: 2 KB Pages 32..63 or 4 KB Pages 16..31; 64-bit ECC writes | Sector 4 (64 KB, `SNB=4`); 32-bit (`x32`) writes @ 3.3 V | Sector 4 (64 KB, `SNB=4`); 32-bit (`x32`) writes @ 3.3 V |
| **SDIO / SPI / BLOCK** | Omitted (`ENABLE_SD=0`, `ENABLE_BLOCK=0`) | SDIO 4-bit (`PC8`–`PC12`, `PD2` AF12, `sdio_e407.S`) | SPI3 (`PC10`/`PC11`/`PC12` AF6, `PD2` CS, 5.25 MHz, `sd_spi_p407.S`) |
| **Kernel Size** | 35,688 bytes (6.8% of 512 KB) | 49,528 bytes (4.7% of 1024 KB) | 49,512 bytes (4.7% of 1024 KB) |

---

## 6. ANS Forth 94 (ISO/IEC 15145:1997) & Forth 2012 Standards Compliance

Full E407/P407 builds include **542 ROM words** with **all 13 of 13 Base word sets at 100%** and **11 of 13 Extension word sets at 100%**; `ENVIRONMENT?` dynamically reflects active `-D ENABLE_*` build flags.

| Word Set | Base | Extension | Build Flag / Notes |
| :--- | :---: | :---: | :--- |
| **`CORE`** (ANS 94 & Forth 2012) | **133 / 133 (100%)** | **49 / 49 (100%)** | Always enabled; full `CORE-EXT` (`VALUE`, `DEFER`/`IS`/`ACTION-OF`, `:NONAME`, `?DO`, `MARKER`, `C"`, `PARSE-NAME`, `2>R`/`2R>`/`2R@`, `ROLL`, `HOLDS`, `SAVE-INPUT`/`RESTORE-INPUT`) + Forth 2012 `#`/`$`/`%`/`'c'` prefixes |
| **`EXCEPTION`** | **2 / 2 (100%)** | **2 / 2 (100%)** | Always enabled (`CATCH`, `THROW`, `ABORT`, `ABORT"`); saves/restores `LOCSP` |
| **`SEARCH`** | **9 / 9 (100%)** | **5 / 5 (100%)** | Always enabled + `VOCABULARY` (16-deep `CONTEXT`) |
| **`LOCALS`** | **1 / 1 (100%)** | **2 / 2 (100%)** | `ENABLE_LOCALS` (default `1`); `(LOCAL)`, `LOCALS\|`, `{: ... :}`, `TO` |
| **`BLOCK`** | **8 / 8 (100%)** | **6 / 6 (100%)** | `ENABLE_BLOCK` (`1` on E407/P407, `0` on G474); 4 KB LRU cache + vectored `'BLK-READ`/`'BLK-WRITE` |
| **`FACILITY`** | **3 / 3 (100%)** | **37 / 37 (100%)** | `ENABLE_FACILITY_EXT` (default `1`); structures (`BEGIN-STRUCTURE`/`FIELD:`/`CFIELD:`/`+FIELD`/`END-STRUCTURE`), DWT `MS` & `TIME&DATE`, `EMIT?`, VT100 `EKEY`/`EKEY?`/`EKEY>CHAR`/`EKEY>FKEY` + 25 `K-*` constants |
| **`TOOLS`** | **5 / 5 (100%)** | 18 / 22 (82%) | `ENABLE_TOOLS` (default `1`); `.S`, `?`, `DUMP`, `SEE` (Thumb-2 `BL`/trampoline decompiler), `WORDS`, `AHEAD`, `CS-PICK`, `CS-ROLL`, `FORGET`, `N>R`, `NR>`, `NAME>*`, `SYNONYM`, `TRAVERSE-WORDLIST`, `[IF]`/`[ELSE]`/`[THEN]`/`[DEFINED]`/`[UNDEFINED]` (omits `ASSEMBLER`/`CODE`/`;CODE`) |
| **`STRING`** | **8 / 8 (100%)** | **3 / 3 (100%)** | `ENABLE_STRING` (default `1`); `-TRAILING`, `/STRING`, `BLANK`, `CMOVE`, `CMOVE>`, `COMPARE`, `SEARCH`, `SLITERAL`, `REPLACES`, `SUBSTITUTE`, `UNESCAPE` |
| **`DOUBLE`** | **20 / 20 (100%)** | **3 / 3 (100%)** | `ENABLE_DOUBLE` (default `1`); 64-bit arithmetic, 96-bit `M*/`, trailing-`.` literals, `2LITERAL`, `2CONSTANT`, `2VARIABLE`, `2VALUE`+`TO`, `2ROT`, `DU<` |
| **`FILE`** | **21 / 21 (100%)** | **8 / 8 (100%)** | `ENABLE_FILE` (defaults to `ENABLE_SD`); pure-assembly FAT32 over SDIO (E407) / SPI3 (P407) with `FAT-MOUNT`, `FAT-FORMAT`, `DIR`, `INCLUDED`, `REQUIRE`, `S\"` |
| **`FLOAT`** | **31 / 31 (100%)** | 17 / 48 (35%) | `ENABLE_FLOAT` (default `1`); hardware `FPv4-SP` `binary32`, 256-deep `F:` stack, `FLASH-SAVE` `(FLIT)` support |
| **`MEMORY`** | **3 / 3 (100%)** | — | `ENABLE_MEMORY` (default `1`); `ALLOCATE`, `FREE`, `RESIZE` over 16 KB coalescing SRAM heap (`0x20012000`–`0x20015FBF`) |
| **`XCHAR`** (Forth 2012) | **10 / 10 (100%)** | **11 / 11 (100%)** | `ENABLE_XCHAR` (default `1`); native UTF-8 Unicode encoding/decoding, `XEMIT`/`XKEY`, `XHOLD`, `XC-WIDTH`/`X-WIDTH`, `-TRAILING-GARBAGE`, `PARSE` |

---

## 7. Custom, Platform & Non-Standard Extensions Reference

In addition to the 13 ANS Forth 94 / Forth 2012 standard word sets, `forth-cortex-m4` provides the following platform and interactive development words:

### RAM Dictionary Checkpointing (SwiftForth-Style)
| Word | Stack Effect | Description |
| :--- | :--- | :--- |
| **`GILD`** | `( -- )` | Records the current `DP` and `FORTH-WORDLIST` head as the rollback checkpoint, protecting all RAM definitions compiled prior to `GILD` from future `EMPTY` calls. |
| **`EMPTY`** | `( -- )` | Rolls back transient RAM definitions to the last `GILD` checkpoint (or to the clean post-boot / post-`FLASH-SAVE` state if `GILD` has not been called) and resets `ONLY FORTH DEFINITIONS` without modifying Flash. |

### Persistent Flash Extended Dictionary (`-D ENABLE_FLASH_DICT=1`)
| Word | Stack Effect | Description |
| :--- | :--- | :--- |
| **`FLASH-SAVE`** | `( -- )` | Relocates all RAM dictionary words (`0x20002000..DP`) into the 64 KB Flash Extended Dictionary (`0x08010000`), binds variables to writable SRAM (`VDP`), resets `DP = 0x20002000`, and clears the RAM `GILD` checkpoint. |
| **`FLASH-RESET`** | `( -- )` | Erases the Flash Extended Dictionary (`0x08010000`), restoring the bare ROM dictionary. |
| **`FLASH-INFO`** | `( -- )` | Displays Flash Extended Dictionary byte usage (`used / 65536`) and writable `VDP` variable usage. |

### microSD HAL & Partition Inspector (`-D ENABLE_SD=1`, Olimex E407/P407)
| Word | Stack Effect | Description |
| :--- | :--- | :--- |
| **`SD-INIT`** | `( -- ior )` | Initializes the microSD card (SDIO on E407, SPI3 on P407); returns `0` on success or a negative error code. |
| **`SD-INFO`** | `( -- )` | Prints card type (`SDHC/SDXC` or `SDSC`), RCA, total 512-byte sectors, and capacity in MB. |
| **`SD-PROBE`** | `( -- )` | Read-only partition table inspector: reports `0x55AA` MBR entries, GPT (`EFI PART`), and BSD disklabel partitions. |
| **`SD-READ`** | `( addr lba -- ior )` | Reads one 512-byte sector at `lba` into `addr`. |
| **`SD-WRITE`** | `( addr lba -- ior )` | Writes one 512-byte sector from `addr` to `lba`. |

### FAT32 Volume Utilities (`-D ENABLE_FILE=1`, Olimex E407/P407)
| Word | Stack Effect | Description |
| :--- | :--- | :--- |
| **`FAT-MOUNT`** | `( -- ior )` | Auto-detects and mounts a FAT32 partition (superfloppy LBA 0, MBR `0x0B`/`0x0C`, or GPT); returns `0` on success. |
| **`FAT-FORMAT`** | `( -- ior )` | Formats the microSD card with a clean MBR (`type=0x0C`, start LBA 2048), FAT32 BPB/FSInfo, FAT1/FAT2, and root directory, then mounts it. |
| **`DIR`** | `( -- )` | Lists 8.3 filenames in the mounted FAT32 root directory. |

### Block Storage & VT100 Editor (`-D ENABLE_BLOCK=1`, `-D ENABLE_EDITOR=1`)
| Word | Stack Effect | Description |
| :--- | :--- | :--- |
| **`BLOCK-OFFSET`** | `( -- a-addr )` | User variable holding the base 512-byte SD LBA for Forth block `0` (default `0`). |
| **`'BLK-READ`** / **`'BLK-WRITE`** | `( -- a-addr )` | Vectored execution tokens `( addr blk -- ior )` allowing `BLOCK`/`BUFFER`/`FLUSH` to target raw SD sectors, a partition offset, or RAM/file backends. |
| **`EDIT`** | `( u -- )` | Launches the full-screen VT100 16×64 interactive editor on block `u` (`Ctrl-S` save, `Ctrl-W` wipe, `Ctrl-N`/`Ctrl-P` next/prev, `Ctrl-Q` quit). |
| **`WIPE`** | `( u -- )` | Fills block `u` with ASCII spaces (`0x20`) and marks it dirty (`UPDATE`). |

### Vocabularies, Introspection & Low-Level Utilities
| Word | Stack Effect | Description |
| :--- | :--- | :--- |
| **`VOCABULARY`** | `( "<spaces>name" -- )` | Creates a named wordlist that replaces the top of the search order when executed. |
| **`XT>NFA`** | `( xt -- nfa \| 0 )` | Reverse-maps an execution token to its Name Field Address across the active search order. |
| **`DECODE-BL`** | `( xt -- target \| 0 )` | Decodes the 32-bit Thumb-2 `BL` action at `xt` (following RAM trampolines), returning `0` for `CODE` primitives. |
| **`.HEX`** / **`.HEX2`** / **`.HEX8`** / **`.N`** | `( u -- )` | Non-`BASE`-altering unsigned hex (variable / 2-digit / 8-digit) and spaceless decimal formatters. |
| **`NFA>LFA`** / **`NFA>CFA`** / **`IMMED?`** | `( nfa -- addr \| flag )` | CamelForth dictionary header navigation helpers. |
| **`SP@`** / **`SP!`** / **`RP@`** / **`RP!`** | `( -- a-addr )` / `( a-addr -- )` | Direct parameter and return stack pointer access. |
| **`FSP`** / **`FPREC`** | `( -- a-addr )` | Hardware FPU stack pointer (`0x20000800` top) and `F.`/`FS.`/`FE.` precision user variables. |
| **`HIDE`** / **`REVEAL`** | `( -- )` | Sets/clears the smudge bit (`0x80`) on `LASTNFA`. |
| **`SAVEU`** | `( -- )` | Copies current `DP` and `LATEST` into the `UINIT` table. |
