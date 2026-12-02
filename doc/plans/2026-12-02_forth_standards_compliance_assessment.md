# ANS Forth 94 & Forth 2012 Compliance Assessment

- **Date**: 2026-12-02
- **Baseline Version**: `v2.1-flash-dict` (`5911b3a`)
- **Kernel Inventory**: 223 words across `forth_m4_prim.inc` (72), `forth_m4_d.inc` (17), `forth_m4_high.inc` (128), and `forth_flash.inc` (6)
- **Target Architecture**: ARM Cortex-M4F (Thumb-2, 32-bit DTC, 128 KB SRAM, 512–1024 KB Flash, hardware FPv4-SP FPU enabled at reset, pure assembly / zero C runtime)

---

## 1. Executive Summary

| Standard / Word Set | Present | Total | Coverage | Key Notes |
| :--- | :---: | :---: | :---: | :--- |
| **CORE** (ANS X3.215-1994 & Forth 2012) | **128** | 133 | **96.2%** | Only 5 words missing (`2OVER`, `ABORT"`, `DEPTH`, `ENVIRONMENT?`, `MOVE`) |
| **CORE-EXT** (ANS Forth 94) | **17** | 46 | **37.0%** | Includes `CASE`/`OF`/`ENDOF`/`ENDCASE`, `HEX`, `NIP`, `TUCK`, `WITHIN`, `\`, `.(`, `PAD`, `TIB`, `AGAIN`, `COMPILE,`, `TRUE`, `FALSE`, `0>` |
| **CORE-EXT** (Forth 2012) | **16** | 49 | **32.7%** | Drops obsolescent `TIB`, adds `DEFER`/`IS`/`ACTION-OF`, `BUFFER:`, `HOLDS`, `PARSE-NAME`, `S\"` |
| **Optional Word Sets (12 total)** | **16** | 258 | **6.2%** | Partial coverage in `DOUBLE` (6/20), `FACILITY` (2/3), `TOOLS` (2/5 + 2/21), `STRING` (3/8), `SEARCH` (1/9), `BLOCK` (1/8 + 1/6), `EXCEPTION` (0/2 + 1/2), `FILE` (1/21), `XCHAR` (0/10 + 2/11); 0% in `FLOAT`, `LOCALS`, `MEMORY` |

> **Bottom line**: Because `forth-cortex-m4` is derived from Brad Rodriguez's ANS-oriented **CamelForth**, the mandatory **CORE** word set is already **96.2% complete** for both **ANSI X3.215-1994 (ISO/IEC 15145:1997)** and **Forth 2012**. Closing the 5 missing CORE words requires only **1 tiny 2-instruction assembly primitive (`SP@`)** plus ~20 lines of high-level Forth.

---

## 2. CORE & CORE-EXT Detailed Gap Analysis

### 2.1 Missing CORE Words (5 of 133)

| Missing Word | Implementation | Effort / Notes |
| :--- | :--- | :--- |
| `2OVER` | High-level or 4-insn primitive | Trivial (`>R >R 2DUP R> R> 2SWAP` or direct `psp` loads). |
| `ABORT"` | High-level (`immed`) | Trivial — kernel already has `?ABORT` and `S"`: `: ABORT" POSTPONE S" POSTPONE ?ABORT ; IMMEDIATE` (upgrade to `-2 THROW` once `EXCEPTION` is added). |
| `DEPTH` | **Requires `SP@` primitive** | Add 2-instruction `SP@` (`str tos, [psp, #-4]!; mov tos, psp; next`), then `: DEPTH SP@ S0 SWAP - 2/ 2/ 1- ;`. |
| `ENVIRONMENT?` | High-level | Mandatory in ANS 94 (obsolescent in Forth 2012). Minimal compliant stub returns `FALSE` for unknown queries, or reports `/COUNTED-STRING`, `/HOLD`, `/PAD`, `ADDRESS-UNIT-BITS`, `CORE`, `FLOORED`, `MAX-CHAR`, `MAX-N`, `MAX-U`, `STACK-CELLS`, `RETURN-STACK-CELLS`. |
| `MOVE` | High-level | Trivial using existing `CMOVE` and `CMOVE>`: compare `src < dst` to choose direction for overlapping copies. |

### 2.2 Semantic Differences (ANS 94 vs. Forth 2012 CORE)

Even after adding the 5 missing words, full **Forth 2012** CORE conformance requires a few small behavioral upgrades to existing words:
1. **Case-insensitive `FIND`** (Forth 2012 §3.3.1.2): Currently `S=` in `kernel/src/forth_m4_prim.inc` performs exact byte-for-byte comparison, so standard words must be uppercase (`DUP`, not `dup`). ANS 94 only required uppercase recognition; Forth 2012 mandates case-insensitive matching of standard names.
2. **Numeric prefixes in `?NUMBER`** (Forth 2012 §3.4.1.3): `#123` (decimal), `$FF` (hex), `%1010` (binary), and `'c'` (character literal) are not yet parsed by `?NUMBER`.
3. **Interpretation semantics for `S"`**: Currently `S"` is compile-only (valid in ANS 94 CORE; Forth 2012 CORE-EXT/FILE expects interpretation-state string buffers as well).
4. **Double-cell literal input**: `?NUMBER` / `INTERPRET` does not yet detect trailing `.` for double-cell literals (required when `DOUBLE` is claimed).

### 2.3 Missing CORE-EXT Words

- **ANS 94 CORE-EXT missing (29/46)**: `#TIB`, `.R`, `0<>`, `2>R`, `2R>`, `2R@`, `:NONAME`, `<>`, `?DO`, `C"`, `CONVERT`, `ERASE`, `EXPECT`, `MARKER`, `PARSE`, `PICK`, `QUERY`, `REFILL`, `RESTORE-INPUT`, `ROLL`, `SAVE-INPUT`, `SOURCE-ID`, `SPAN`, `TO`, `U.R`, `U>`, `UNUSED`, `VALUE`, `[COMPILE]`.
- **Forth 2012 CORE-EXT missing (33/49)**: Same (minus obsolescent `#TIB`, `CONVERT`, `EXPECT`, `QUERY`, `SPAN`), plus `ACTION-OF`, `BUFFER:`, `DEFER`, `DEFER!`, `DEFER@`, `HOLDS`, `IS`, `PARSE-NAME`, `S\"`.
- **Implementation**: Almost all of these are **100% high-level Forth** once `SP@` (for `PICK`, `ROLL`) and `RP@` (or `2>R`/`2R>`/`2R@` primitives) are present.

---

## 3. Assessment of the 12 Optional Word Sets

| Word Set | Current (Base / Ext) | Reasonable Scope on Cortex-M4 | High-Level vs. Low-Level |
| :--- | :---: | :--- | :--- |
| **`EXCEPTION`** | 0/2 · 1/2 | **100%** (`CATCH`, `THROW`, `ABORT"`) | **High-level** once `SP@` and `RP@` (2 tiny asm primitives) + 1 `HANDLER` user slot exist. |
| **`SEARCH`** | 1/9 · 0/5 | **100%** (all 9 base + 5 ext) | **Mostly high-level**, but requires factoring `FIND` and `CREATE`/`:` to use search-order/current wordlists, and updating `FLASH-SAVE` (`forth_flash.inc`) to persist/remap wordlist heads. |
| **`LOCALS`** | 0/1 · 0/2 | **100%** (`(LOCAL)`, `LOCALS|`, `{:`) | **Hybrid**: Parser & compile-time symbol table are **high-level** (with a hook in `FIND`/`;`/`EXIT`), while **3–4 tiny asm primitives** (`(LALLOC)`, `(L@)`, `(L!)`, `(LFREE)`) using a dedicated locals stack or frame pointer make runtime fast and safe with `DO`/`>R`. |
| **`TOOLS`** | 2/5 · 2/21 | **~85%** (100% base: `.S`, `DUMP`, `SEE`; most ext: `[IF]`/`[ELSE]`/`[THEN]`, `[DEFINED]`/`[UNDEFINED]`, `AHEAD`, `CS-PICK`/`CS-ROLL`, `N>R`/`NR>`, `SYNONYM`, `TRAVERSE-WORDLIST`, `NAME>*`, `FORGET`; skip `EDITOR`, optional Thumb-2 `ASSEMBLER`/`;CODE`) | **~95% high-level** once `SP@` and `RP@` exist. Only `;CODE`/`ASSEMBLER` requires Thumb-2 machine-code emission. |
| **`STRING`** | 3/8 · 0/3 | **100%** (`-TRAILING`, `BLANK`, `COMPARE`, `SEARCH`, `SLITERAL`, plus Forth 2012 `REPLACES`, `SUBSTITUTE`, `UNESCAPE`) | **100% pure high-level** using existing `CMOVE`, `CMOVE>`, `FILL`, `SCAN`, `SKIP`, `S=`. |
| **`DOUBLE`** | 6/20 · 0/3 | **100%** (all 20 base + 3 ext) | **~95% pure high-level**. Optional 2-insn asm for `D2*`/`D2/`; small `?NUMBER` hook for trailing `.` double literals. |
| **`FACILITY`** | 2/3 · 0/37 | **~85%** (`PAGE`, `BEGIN-STRUCTURE`/`+FIELD`/`FIELD:`/`CFIELD:`/`END-STRUCTURE`, `EMIT?`, `MS`, VT100 `EKEY`/`K-*`; `TIME&DATE` needs RTC) | **Mixed**: `PAGE`, structures, and VT100 `EKEY` decoding are **high-level**; `EMIT?` (UART TX-empty), `MS` (SysTick 1 ms tick), and `TIME&DATE` (STM32 RTC) need **tiny HAL asm hooks**. |
| **`MEMORY`** | 0/3 · — | **100%** (`ALLOCATE`, `FREE`, `RESIZE`) over a carved SRAM heap (e.g., 16–32 KB) | **100% pure high-level** (free-list allocator with block headers and coalescing). |
| **`FLOAT`** | 0/31 · 0/48 | **~75%** (full 31 base + common ext in IEEE-754 single-precision `binary32`, which meets the ≥6-digit standard requirement; both MCUs already enable Cortex-M4F FPv4-SP in `Reset_Handler`) | **Requires low-level asm** for FP stack + hardware VFP instructions (`vadd.f32`, `vmul.f32`, `vdiv.f32`, `vsqrt.f32`, `vcvt.*`, `vldr`/`vstr`). Formatting (`REPRESENT`, `F.`, `>FLOAT`), `FCONSTANT`/`FVARIABLE`/`FLITERAL`, and transcendentals (`FSIN`, `FCOS`, `FLN`, `FEXP`) can be **high-level**. |
| **`BLOCK`** | 1/8 · 1/6 | **Partial / Hardware-dependent** (1024-byte blocks fit external SPI Flash, Olimex E407 microSD, or a RAM-disk; awkward on internal STM32 Flash due to 2–128 KB erase granularity) | **High-level** buffer manager (`BLOCK`, `BUFFER`, `UPDATE`, `FLUSH`, `LOAD`, `LIST`, `THRU`) over **2 low-level storage HAL primitives** (`BLOCK-READ`, `BLOCK-WRITE`). |
| **`FILE`** | 1/21 · 0/8 | **Conditional** — requires a filesystem + storage media (e.g., FatFs on Olimex E407 microSD, LittleFS on SPI Flash, or host-serial/semihosting proxy) | **Requires low-level FS + block driver** underneath; Forth `OPEN-FILE`/`READ-LINE`/`INCLUDED`/`REQUIRE` are thin high-level wrappers. |
| **`XCHAR`** | 0/10 · 2/11 | **100% technically feasible** as UTF-8 over 8-bit serial UART, though low value on bare-metal MCU console | **100% pure high-level** over `KEY`/`EMIT`/`C@`/`C!`. |

---

## 4. Recommended Implementation Priority Order

The order below balances **architectural dependencies**, **developer productivity**, **embedded usefulness**, and **flash/RAM efficiency** (and naturally places `SEARCH` and `LOCALS` at the top once the 2-instruction `SP@`/`RP@` + `EXCEPTION` foundation is in place):

1. **Phase 0 — Complete `CORE` (100%) + Essential Primitives**:
   - Add `SP@`, `RP@` (4 Thumb-2 instructions total), plus `2OVER`, `ABORT"`, `DEPTH`, `ENVIRONMENT?`, `MOVE`.
   - Optionally add case-insensitive `FIND`, `PARSE` / `PARSE-NAME`, and `#`/`$`/`%` prefixes for Forth 2012 CORE readiness.
2. **Phase 1 — `EXCEPTION` (`CATCH`, `THROW`, `ABORT"`)**:
   - Tiny footprint (~15 lines high-level Forth + 1 `HANDLER` user variable).
   - Provides clean standard error handling (`THROW` codes) for `SEARCH`, `LOCALS`, `INTERPRET`, and all later word sets.
3. **Phase 2 — `SEARCH` (Search-Order Word Set)**:
   - Unlocks clean modular vocabularies for hardware peripherals (`GPIO`, `SPI`, `I2C`, `TIM`, `FLASH`), hides internal kernel factors, and integrates cleanly with `LOCALS`.
   - Update `FLASH-SAVE` to persist wordlist heads alongside `FORTH-WORDLIST`.
4. **Phase 3 — `LOCALS` (`(LOCAL)`, `LOCALS|`, `{:`)**:
   - Dramatically improves readability and maintainability of complex Forth words (including later `TOOLS`, `FLOAT`, and peripheral drivers) without stack-juggling errors.
   - Use a small dedicated locals stack + 3–4 assembly primitives (`(LALLOC)`, `(L@)`, `(L!)`, `(LFREE)`) so locals never conflict with `DO`/`LOOP` or `>R`/`R>`.
5. **Phase 4 — `TOOLS` (Base `.S`, `DUMP`, `SEE` + Conditional Compilation `[IF]`/`[ELSE]`/`[THEN]`/`[DEFINED]` + `TRAVERSE-WORDLIST`)**:
   - Essential interactive debugging and portable library loading (`[DEFINED]` / `[IF]`) on live STM32 hardware.
6. **Phase 5 — `STRING` (100% High-Level)**:
   - Small, zero-assembly addition (`-TRAILING`, `BLANK`, `COMPARE`, `SEARCH`, `SLITERAL`) needed by parsers, `LOCALS`, and CLI commands.
7. **Phase 6 — `DOUBLE` (100% High-Level + `.` Literal Hook)**:
   - Completes the 64-bit integer math suite already 30% present in the kernel (`D+`, `D-`, `D<`, `DNEGATE`, `M*/`, `M+`).
8. **Phase 7 — `FACILITY` (`PAGE`, `BEGIN-STRUCTURE`/`FIELD:`, `MS`, `EMIT?`, optional `EKEY`/`TIME&DATE`)**:
   - Structures (`BEGIN-STRUCTURE`/`+FIELD`/`FIELD:`) are invaluable for STM32 register maps; `MS` only needs a 1 ms SysTick counter.
9. **Phase 8 — `FLOAT` (Hardware Single-Precision FPv4-SP)**:
   - Leverages the already-enabled Cortex-M4F FPU for DSP, PID control, and sensor math.
10. **Phase 9 — `MEMORY` (`ALLOCATE`, `FREE`, `RESIZE`)**:
    - Pure high-level heap over SRAM when dynamic buffers are needed.
11. **Phase 10 — `BLOCK` & `FILE`**:
    - Best deferred until an SDIO/SPI storage driver (e.g., Olimex E407 microSD card or external QSPI/SPI Flash) is implemented.
12. **Phase 11 — `XCHAR`**:
    - Lowest priority for bare-metal embedded Forth; straightforward pure high-level UTF-8 library if ever needed.
