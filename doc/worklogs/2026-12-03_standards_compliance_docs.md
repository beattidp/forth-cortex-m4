# Worklog: Document ANS 94 & Forth 2012 Compliance Across README, Spec, and User Manual

- **Date**: 2026-12-03
- **Time**: 17:19 MST
- **Agent**: Antigravity Assistant
- **User**: beattidp
- **Branch**: `main`

---

## 1. Objective
Audit exact current ANS Forth 94 (ISO/IEC 15145:1997) and Forth 2012 word-set compliance across all 314 ROM words, and document it consistently in `README.md`, `doc/specification.md`, and `doc/user-manual.md`.

---

## 2. Changes Made
- Ran mechanical word-set audit across all `kernel/src/*.inc` files:
  - **100% Complete (6 word sets)**: `CORE` (133/133), `EXCEPTION`+`EXT` (4/4), `SEARCH`+`EXT` (14/14), `LOCALS`+`EXT` (3/3), `BLOCK`+`EXT` (14/14 on E407/P407), `FACILITY` Base (3/3).
  - **Partial / Planned**: `CORE-EXT` (19/46 ANS 94, 18/49 Forth 2012), `TOOLS` (2/5 + 2/21), `STRING` (3/8 + 0/3), `DOUBLE` (6/20 + 0/3), `FACILITY-EXT` (0/37), `FLOAT` (0/31 + 0/48), `MEMORY` (0/3), `FILE` (2/21 + 1/8), `XCHAR` (0/10 + 2/11).
- Updated `README.md` (added Olimex STM32-P407 to supported boards table + full compliance table + updated feature summary).
- Updated `doc/specification.md` (added Section 6: ANS 94 & Forth 2012 Standards Compliance).
- Updated `doc/user-manual.md` (added Section 6c: Standards Compliance summary & `ENVIRONMENT?` note).
