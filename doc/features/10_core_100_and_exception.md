# Feature 10: 100% ANS Forth 94 / Forth 2012 `CORE` + `EXCEPTION` Word Sets

- **Date**: 2026-12-02
- **Release Tag**: `v2.3-core-exception`
- **Target Verification**: Olimex STM32-E407 (`STM32F407ZGT6`); clean build verified on ST Nucleo-G474RE (`STM32G474RET6`)
- **Firmware Size**: 17,124 bytes (`olimex_e407`) / 17,196 bytes (`nucleo_g474re`) — 268 total kernel words

---

## 1. Standards Coverage Achieved
| Word Set | Coverage |
| :--- | :---: |
| **`CORE`** (ANS X3.215-1994 & Forth 2012) | **133 / 133 (100.0%)** |
| **`EXCEPTION` + `EXCEPTION-EXT`** | **4 / 4 (100.0%)** |
| **`SEARCH` + `SEARCH-EXT`** | **14 / 14 (100.0%)** |
| **`LOCALS` + `LOCALS-EXT`** | **3 / 3 (100.0%)** |

---

## 2. Implementation Summary
- **Thumb-2 Primitives (`kernel/src/forth_m4_prim.inc`)**:
  - `2OVER` (`TWOOVER`): 6-instruction direct stack primitive.
  - `SP@` (`PSP_FETCH`) and `RP@` (`RSP_FETCH`): 3-instruction stack-pointer introspection primitives.
  - Zero-initialized `HANDLER` user slot at `UP + 128` in `forth_cold`.
- **Completed `CORE` Words (`kernel/src/forth_m4_high.inc`)**:
  - `DEPTH`: `( -- +n )` via `SP@ S0 SWAP - 2/ 2/ 1-`.
  - `MOVE`: `( addr1 addr2 u -- )` overlap-safe copy dispatching to `CMOVE>` when `addr1 < addr2` (unsigned) else `CMOVE`.
  - `ENVIRONMENT?`: `( c-addr u -- false | i*x true )` answering `ADDRESS-UNIT-BITS` (8), `FLOORED` (FALSE), `MAX-CHAR` (255), `MAX-N`, `MAX-U`, `/COUNTED-STRING` (255), `/HOLD` (1024), `/PAD` (1024), `STACK-CELLS` (128), `RETURN-STACK-CELLS` (512), `CORE`, `EXCEPTION`, `SEARCH-ORDER`, and `LOCALS`.
  - `ABORT"` + `(ABORT")`: compiles `S"` + conditional `-2 THROW` (prints message when uncaught; silent `-2` when caught).
- **`EXCEPTION` + `EXCEPTION-EXT` (`kernel/src/forth_m4_high.inc`)**:
  - `HANDLER` (`douser`, `UP + 128`): linked list of `CATCH` frames on `RSP`; reset to `0` on `QUIT`.
  - `CATCH ( i*x xt -- j*x 0 | i*x n )`: saves `SP@`, `LOCSP @`, and `HANDLER @` onto `RSP`, sets `HANDLER = RP@`, executes `xt`, and restores state cleanly on normal return.
  - `THROW ( k*x n -- k*x | i*x n )`: no-op on `0`; if `HANDLER @ != 0`, unwinds `RSP`, restores `HANDLER`, `LOCSP` (preventing local-frame leaks across nested `LOCALS`), and `PSP` depth, returning `n`; if uncaught, prints `THROW n` (quiet for `-1`/`-2`), resets `PSP`, and enters `QUIT`.
  - `ABORT`: upgraded to `-1 THROW`.

---

## 3. Verification
- `pio run -e nucleo_g474re -e olimex_e407`: **SUCCESS** (0 warnings, 0 errors).
- `python3 tests/test_core_exception.py --port /dev/ttyUSB0` on Olimex STM32-E407: **34/34 PASS** (including `THROW` unwinding across 2 nested `{: ... :}` local frames with `LOCSP == 0x20001000` verified).
