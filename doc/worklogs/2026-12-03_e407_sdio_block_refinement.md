# Worklog: Refined E407 SDIO Plan (Partition Detection, Raw vs. Block-File, VT100 Editor)

- **Date**: 2026-12-03
- **Time**: 03:27 MST
- **Agent**: Antigravity Assistant
- **User**: beattidp
- **Branch**: `main`

---

## 1. Objective
Expand the E407 microSD / `BLOCK` design plan to address disk format and partition detection (including BSD disklabels), raw block device vs. filesystem-backed block files, and a VT100 full-screen block editor (`EDITOR` vocabulary).

---

## 2. Updates
- Updated [2026-12-03_e407_sdio_block_plan.md](file:///home/beattidp/Documents/antigravity/forth-cortex-m4/doc/plans/2026-12-03_e407_sdio_block_plan.md) with:
  - Read-only `SD-PROBE` supporting MBR, GPT (`EFI PART`), BSD disklabel (`0x82564557` at LBA 1 or inside `0xA5`/`0xA6`/`0xA9` slices), and FAT VBR detection.
  - Vectored/partition-aware `BLOCK` backend cleanly separating raw partitions from future FAT32 block-file (`BLOCKS.FB`) mounting.
  - `PAGE` (`FACILITY` base 3/3) + `VOCABULARY EDITOR` (`EDIT`) 16×64 VT100 full-screen block editor built in high-level Forth using `AT-XY`, `KEY`, and `LOCALS`.
  - 4-phase rollout (Phase A: SDIO + `SD-PROBE` read-only inspection → Phase B: `BLOCK`/`BLOCK-EXT` → Phase C: `PAGE` + `EDITOR` → Phase D: optional FAT32/`FILE`).
