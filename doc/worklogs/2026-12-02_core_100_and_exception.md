# Worklog: Tag v2.2-search-locals & Implement 100% CORE + EXCEPTION

- **Date**: 2026-12-02
- **Time**: 20:00 MST
- **Agent**: Antigravity Assistant
- **User**: beattidp
- **Branch**: `main`

---

## 1. Objective
Tag the verified `SEARCH` + `LOCALS` milestone (`v2.2-search-locals`), then close the final 5 `CORE` words and implement the full `EXCEPTION` + `EXCEPTION-EXT` word set with live hardware verification on the **Olimex STM32-E407**.

---

## 2. Changes Made
- **Milestone Tag**: Created annotated tag `v2.2-search-locals` on `c666ea2`.
- **`kernel/src/forth_m4_prim.inc`**: Added `2OVER`, `SP@`, `RP@`, and zero-initialization of `HANDLER` (`UP + 128`) in `forth_cold`.
- **`kernel/src/forth_m4_high.inc`**: Added `HANDLER`, `DEPTH`, `MOVE`, `CATCH`, `THROW`, `(ABORT")`, `ABORT"`, `ENV=`, `ENVIRONMENT?`; upgraded `ABORT` to `-1 THROW` and `QUIT` to reset `HANDLER = 0`.
- **`tests/test_core_exception.py`**: Added 34-check hardware test suite verifying `DEPTH`, `2OVER`, overlap-safe `MOVE`, `ENVIRONMENT?`, `CATCH`/`THROW`, nested `CATCH`, `ABORT`, `ABORT"`, and `THROW` unwinding across nested `{: ... :}` locals frames.
- **Docs**: Updated `doc/specification.md`, `doc/user-manual.md`, and created `doc/features/10_core_100_and_exception.md`.

---

## 3. Verification Results
- Mechanical word-set audit: **CORE 133/133 (100%)**, **EXCEPTION+EXT 4/4 (100%)**, **SEARCH+EXT 14/14 (100%)**, **LOCALS+EXT 3/3 (100%)** (268 total words).
- `pio run -e nucleo_g474re -e olimex_e407`: **SUCCESS** (`17,124 B` E407 / `17,196 B` G474).
- `python3 tests/test_core_exception.py --port /dev/ttyUSB0`: **34/34 PASS**.
