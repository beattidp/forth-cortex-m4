# Worklog: Design Plan for SEARCH + LOCALS Word Sets

- **Date**: 2026-12-02
- **Time**: 16:43 MST
- **Agent**: Antigravity Assistant
- **User**: beattidp
- **Branch**: `main`

---

## 1. Objective
Draft a concrete, kernel-accurate implementation plan for the Forth 2012 **`SEARCH`** (Search-Order) and **`LOCALS`** word sets on `forth-cortex-m4`, targeting live hardware verification on the **Olimex STM32-E407** (which now also has an SD card installed for future `BLOCK`/`FILE` work).

---

## 2. Design Highlights
- **User Area (`UP = 0x20001040`)**: Uses existing free slots `+44..+124` for `CURRENT`, `ORDER#`, `LASTNFA`, `LOCSP`, `LOCAL#`, and `CONTEXT[0..15]` (16-deep search order). `FORTH-WORDLIST` aliases `LATEST` (`UP+28`), preserving 100% backwards compatibility with `FLASH-SAVE`.
- **Dedicated Locals SRAM (`0x20000800`–`0x20000FFF`)**: 1 KB compile-time local name table (`0x20000800`–`0x20000BFF`) + 1 KB runtime locals stack (`LOCSP` growing down from `0x20001000`), completely isolated from `RSP` so locals never conflict with `DO`/`LOOP` or `>R`/`R>`.
- **Automatic `EXIT` Cleanup**: `(LALLOC)` pushes a `lfree_trampoline` return address onto `RSP`, ensuring early `EXIT` never leaks a local frame with zero overhead on non-local words.
- **`FLASH-SAVE` Compatibility**: Adding `(LALLOC)`, `(L@)`, and `(L!)` inline-cell skips alongside `LIT` in `kernel/src/forth_flash.inc` allows words using `{: ... :}` or `LOCALS|` to be saved to Flash and survive reset.

---

## 3. Deliverables Created
- Created [2026-12-02_search_and_locals_plan.md](file:///home/beattidp/Documents/antigravity/forth-cortex-m4/doc/plans/2026-12-02_search_and_locals_plan.md).
