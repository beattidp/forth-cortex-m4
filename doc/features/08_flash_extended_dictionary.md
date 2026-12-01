# Persistent Flash Extended Dictionary

## 1. Overview
The `forth-cortex-m4` kernel supports relocating runtime-compiled Forth words from SRAM (`0x20002000+`) into a dedicated 64 KB on-chip Flash region (`0x08010000`–`0x0801FFFF`) on both **ST Nucleo-G474RE (`STM32G474RET6`)** and **Olimex STM32-E407 (`STM32F407ZGT6`)**.

Key capabilities:
- **Incremental Persistence**: `FLASH-SAVE` can be invoked multiple times. If an extended dictionary already exists in Flash, it is merged with newly compiled RAM words in an SRAM staging buffer, erased, and reprogrammed cleanly.
- **Writable Flashed Variables**: `VARIABLE` and `VARIABLE ... ALLOT` arrays are relocated into Flash as lightweight `docon` pointers backed by a dedicated 24 KB writable SRAM variable region (`0x20018000`–`0x2001DFFF`, tracked by `VDP`). Variables retain their live values immediately after `FLASH-SAVE` and initialize cleanly to zero across hardware resets while remaining 100% writable.
- **Boot-Time Discovery & Kernel Safety**: `forth_cold` validates the 24-byte metadata header at `0x08010000` (`MAGIC = "FORT"` and `KERNEL_END == ROM_LATEST`). If the base kernel is rebuilt and `ROM_LATEST` moves, stale Flash words are safely ignored.
- **Factory Restoration**: `FLASH-RESET` erases `0x08010000`–`0x0801FFFF` and restores `LATEST`, `DP`, and `VDP` to the original ROM dictionary end.

---

## 2. Memory Map & Metadata Header

### Flash Region (`0x08010000`–`0x0801FFFF`, 64 KB)
- **STM32G474RET6 (`boot_nucleo_g474re.S`)**:
  - Runtime-detects `FLASH_OPTR[22]` (`DBANK`): erases Bank 1 Pages `32..63` (2 KB pages, `DBANK=1`) or Pages `16..31` (4 KB pages, `DBANK=0`).
  - Programs strictly 64-bit double-words (8-byte aligned) for hardware ECC compliance, followed by Flash I-Cache/D-Cache reset.
- **STM32F407ZGT6 (`boot_olimex_e407.S`)**:
  - Erases Sector 4 (`SNB=4`, 64 KB) with `PSIZE=10b` (`x32` @ 3.3 V).
  - Programs 32-bit words (`x32`), followed by ART I-Cache/D-Cache reset.

### Metadata Header (`0x08010000`, 24 bytes / 3 double-words)
| Offset | Size | Field | Description |
| :--- | :--- | :--- | :--- |
| `0x00` | 4 | `MAGIC` | `0x464F5254` (`"FORT"`) |
| `0x04` | 4 | `KERNEL_END` | Value of `ROM_LATEST` at save time |
| `0x08` | 4 | `EXT_LATEST` | NFA of last word in Flash extended dictionary |
| `0x0C` | 4 | `EXT_END` | 8-byte-aligned end address of Flash dictionary |
| `0x10` | 4 | `EXT_VDP` | Next free SRAM variable pointer (`>= 0x20018000`) |
| `0x14` | 4 | `RESERVED` | `0x00000000` (8-byte alignment padding) |

### SRAM Layout (`kernel/include/forth_config.h`)
- `0x20002000`–`0x20016FFF` (84 KB): RAM Dictionary & `FLASH-SAVE` Staging Buffer
- `0x20017000`–`0x20017FFF` (4 KB): 2-Pass Relocation Map Table (up to 256 words per save)
- `0x20018000`–`0x2001DFFF` (24 KB): Writable Flashed Variable Area (`VDP`)

---

## 3. Relocation Mechanics (`kernel/src/forth_flash.inc`)
`forth_flash_save_impl` performs a structured 2-pass relocation of all RAM words `[0x20002000 .. DP)`:
1. **Header Links (`LFA`)**: Relocates links pointing into RAM; preserves links to ROM or previously flashed words.
2. **Code Fields (`CFA`)**: Decodes RAM Thumb-2 `BL` trampolines (`0x20001000`–`0x20001020`) and re-encodes direct Flash `BL` instructions to `docolon`, `docon`, `douser`, `dodoes`, or relocated `DOES>` targets (no SRAM trampolines needed because `0x08010000` is within ±16 MB of `0x08000000`).
3. **Writable Variables (`dovar`)**: Allocates the word's RAM PFA size from `VDP`, copies live RAM bytes into the SRAM slot, and emits `BL docon` + `.long vdp_slot` in Flash.
4. **Colon Threads (`docolon`)**: Walks threaded cells, relocating RAM XTs and inline branch targets (`BRANCH`, `?BRANCH`, `(loop)`, `(+loop)`), re-encoding inline `(DOES>)` `BL dodoes`, relocating exact `[']` RAM XTs after `LIT`, and preserving inline `LIT` integers and `(S")` counted strings verbatim.

---

## 4. User Forth API
- `FLASH-SAVE ( -- )`: Relocates and saves all current RAM words into Flash (appending to any existing Flash extended dictionary), resets `DP` to `0x20002000`, and updates `LATEST` and `VDP`.
- `FLASH-RESET ( -- )`: Erases the 64 KB Flash extended dictionary region and restores `LATEST` to `ROM_LATEST`, `DP` to `0x20002000`, and `VDP` to `0x20018000`.
- `FLASH-INFO ( -- )`: Displays Flash extended dictionary usage (`used / 65536 bytes`) and allocated `VDP` variable SRAM bytes.

---

## 5. Verification
Verified on live hardware via `tests/test_flash_dict.py` on both **ST Nucleo-G474RE** and **Olimex STM32-E407** across:
- Initial `FLASH-RESET` and `FLASH-INFO`
- Batch 1 save (`CONSTANT`, writable `VARIABLE`, colon words, `DO ... LOOP`, `."` strings)
- Incremental Batch 2 save (`VARIABLE ... ALLOT` array + colon words calling Batch 1 flashed words)
- Real hardware MCU reset (OpenOCD SRST on G474, J-Link reset on E407) with full post-reset execution and variable writes
- Final `FLASH-RESET` + hardware reset confirming restoration of the original ROM dictionary
