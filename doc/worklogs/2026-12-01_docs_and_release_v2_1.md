# Worklog: Technical Specification, User Manual, README & v2.1 Release Tag

- **Date**: 2026-12-01
- **Time**: 03:12 MST
- **Agent**: Antigravity Assistant
- **User**: beattidp
- **Branch**: `main`

---

## 1. Objective
Draft the project-level technical specification and user manual, refresh `README.md` to reflect pure-assembly boot and the persistent Flash Extended Dictionary milestone, tag `v2.1-flash-dict`, and push `main` and tags upstream.

---

## 2. Changes Made
- Created `doc/specification.md`: Complete VM register allocation, DTC dictionary header & trampoline architecture, 128 KB SRAM & 64 KB Flash memory maps, 24-byte Flash dictionary metadata protocol, relocation rules, and STM32G474RE / STM32F407ZG HAL specifications.
- Created `doc/user-manual.md`: Practical guide covering prerequisites, building & flashing both boards, serial REPL usage, Forth quick start, `FLASH-SAVE` / `FLASH-INFO` / `FLASH-RESET` workflows (incremental saves and writable flashed variables), automated hardware test commands, and troubleshooting.
- Updated `README.md`: Updated platform table with firmware sizes (~12.3 KB), added Flash Extended Dictionary feature summary and REPL example, added test commands, and linked `doc/specification.md`, `doc/user-manual.md`, and `doc/features/08_flash_extended_dictionary.md`.
- Tagged milestone `v2.1-flash-dict` and pushed `main` + tags to `origin`.
