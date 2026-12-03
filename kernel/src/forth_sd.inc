/* forth_sd.inc -- microSD HAL Primitives & Read-Only Partition Inspector (SD-PROBE)
 *
 * Board HAL Contract (implemented in boards/olimex_e407/src/sdio_e407.S;
 * weak stubs below return -1 on boards without SD hardware):
 *   sd_init()                       -> r0 (0 = OK, negative = error)
 *   sd_read_sector(r0=lba, r1=buf)  -> r0 (0 = OK, negative = error)
 *   sd_write_sector(r0=lba, r1=buf) -> r0 (0 = OK, negative = error)
 *   sd_get_info()                   -> r0 (&sd_state: [init, is_sdhc, rca, sectors])
 *
 * Scratch sector buffers (within reserved 4 KB block cache area 0x20016000..0x20016FFF):
 *   SD_BUF0 = 0x20016000 (512 bytes: MBR / LBA 0)
 *   SD_BUF1 = 0x20016200 (512 bytes: GPT / BSD disklabel)
 */

    .equ SD_BUF0, 0x20017000
    .equ SD_BUF1, 0x20017200

/* Weak fallback stubs for boards without SDIO hardware (e.g. Nucleo-G474RE) */
    .weak sd_init
    .thumb_func
sd_init:
    mov   r0, #-1
    bx    lr

    .weak sd_read_sector
    .thumb_func
sd_read_sector:
    mov   r0, #-1
    bx    lr

    .weak sd_write_sector
    .thumb_func
sd_write_sector:
    mov   r0, #-1
    bx    lr

    .weak sd_get_info
    .thumb_func
sd_get_info:
    movs  r0, #0
    bx    lr

/* ===================================================================
 * Low-Level Forth SD Primitives
 * =================================================================== */

/* SD-INIT ( -- ior ) Initialize microSD card via SDIO */
    head SD_INIT_WORD, "SD-INIT", docode
        str   tos, [psp, #-4]!
        push  {r4-r7, lr}
        bl    sd_init
        pop   {r4-r7, lr}
        /* r0 = tos already holds return code! */
        next

/* SD-READ ( addr lba -- ior ) Read 512-byte sector lba into addr */
    head SD_READ_WORD, "SD-READ", docode
        ldr   r1, [psp], #4         /* r1 = addr, r0 (tos) = lba */
        push  {r4-r7, lr}
        bl    sd_read_sector
        pop   {r4-r7, lr}
        next

/* SD-WRITE ( addr lba -- ior ) Write 512-byte sector from addr to lba */
    head SD_WRITE_WORD, "SD-WRITE", docode
        ldr   r1, [psp], #4         /* r1 = addr, r0 (tos) = lba */
        push  {r4-r7, lr}
        bl    sd_write_sector
        pop   {r4-r7, lr}
        next

/* (SD-STATE) ( -- addr ) Return pointer to sd_state [init, is_sdhc, rca, sectors] */
    head SD_STATE_WORD, "(SD-STATE)", docode
        str   tos, [psp, #-4]!
        push  {r4-r7, lr}
        bl    sd_get_info
        pop   {r4-r7, lr}
        next

/* ===================================================================
 * High-Level Read-Only Inspection Words: SD-INFO & SD-PROBE
 * =================================================================== */

/* .HEX ( u -- ) Print u in hexadecimal without changing BASE */
    head DOT_HEX, ".HEX", docolon
        .long BASE_WORD, FETCH, TOR, HEX, UDOT, RFROM, BASE_WORD, STORE, EXIT

/* SD-INFO ( -- ) Initialize if needed and print microSD card summary */
    head SD_INFO_WORD, "SD-INFO", docolon
        .long SD_STATE_WORD, DUP, ZEROEQUAL, QBRANCH, 1f
        .long DROP, XSQUOTE
        .byte 15
        .ascii "SD: no hardware"
        .balign 4
        .long TYPE, CR_WORD, EXIT
1:      .long DUP, FETCH, LIT, 0x53444F4B, EQUAL, QBRANCH, 11f
        .long BRANCH, 2f
11:     .long SD_INIT_WORD, QDUP, QBRANCH, 2f
        .long XSQUOTE
        .byte 14
        .ascii "SD-INIT fail: "
        .balign 4
        .long TYPE, DOT, CR_WORD, DROP, EXIT
2:      /* stack: &sd_state */
        .long XSQUOTE
        .byte 4
        .ascii "SD: "
        .balign 4
        .long TYPE
        .long DUP, CELLPLUS, FETCH, QBRANCH, 3f
        .long XSQUOTE
        .byte 10
        .ascii "SDHC/SDXC "
        .balign 4
        .long TYPE, BRANCH, 4f
3:      .long XSQUOTE
        .byte 5
        .ascii "SDSC "
        .balign 4
        .long TYPE
4:      .long XSQUOTE
        .byte 4
        .ascii "RCA="
        .balign 4
        .long TYPE
        .long DUP, LIT, 8, PLUS, FETCH, LIT, 16, RSHIFT, DOT_HEX
        .long LIT, 12, PLUS, FETCH
        .long DUP, UDOT
        .long XSQUOTE
        .byte 9
        .ascii "sectors ("
        .balign 4
        .long TYPE
        .long LIT, 11, RSHIFT, UDOT
        .long XSQUOTE
        .byte 3
        .ascii "MB)"
        .balign 4
        .long TYPE, CR_WORD, EXIT

/* .BSD-LABEL ( buf -- ) Check for BSD disklabel magic 0x82564557 and list partitions */
    head DOT_BSD_LABEL, ".BSD-LABEL", docolon
        .long DUP, FETCH, LIT, 0x82564557, EQUAL, QBRANCH, 9f
        .long XSQUOTE
        .byte 24
        .ascii "  BSD disklabel found (n"
        .balign 4
        .long TYPE
        .long DUP, LIT, 138, PLUS, CFETCH  /* d_npartitions low byte (<=16) */
        .long LIT, 16, MIN_WORD
        .long DUP, UDOT
        .long XSQUOTE
        .byte 7
        .ascii "parts):"
        .balign 4
        .long TYPE, CR_WORD
        /* stack: buf nparts */
        .long DUP, QBRANCH, 8f
        .long LIT, 0, XDO
1:      .long DUP, LIT, 148, PLUS, II, LIT, 4, LSHIFT, PLUS /* entry addr */
        .long DUP, FETCH, QBRANCH, 2f      /* skip if p_size == 0 */
        .long XSQUOTE
        .byte 4
        .ascii "    "
        .balign 4
        .long TYPE
        .long LIT, 'a', II, PLUS, EMIT
        .long XSQUOTE
        .byte 8
        .ascii ": start="
        .balign 4
        .long TYPE
        .long DUP, CELLPLUS, FETCH, UDOT   /* p_offset */
        .long XSQUOTE
        .byte 4
        .ascii "len="
        .balign 4
        .long TYPE
        .long DUP, FETCH, UDOT             /* p_size */
        .long XSQUOTE
        .byte 3
        .ascii "fs="
        .balign 4
        .long TYPE
        .long LIT, 12, PLUS, CFETCH, UDOT  /* p_fstype (7=4.2BSD, 1=swap, 8=MSDOS) */
        .long CR_WORD, BRANCH, 3f
2:      .long DROP
3:      .long XLOOP, 1b
8:      .long DROP, EXIT
9:      .long DROP, EXIT

/* .GPT-HDR ( buf -- ) Check for "EFI PART" at buf+0 and print summary */
    head DOT_GPT_HDR, ".GPT-HDR", docolon
        .long DUP, FETCH, LIT, 0x20494645, EQUAL
        .long OVERR, CELLPLUS, FETCH, LIT, 0x54524150, EQUAL, ANDD, QBRANCH, 9f
        .long XSQUOTE
        .byte 21
        .ascii "  GPT found: entries="
        .balign 4
        .long TYPE
        .long DUP, LIT, 80, PLUS, FETCH, UDOT
        .long XSQUOTE
        .byte 10
        .ascii "first_lba="
        .balign 4
        .long TYPE
        .long LIT, 40, PLUS, FETCH, UDOT, CR_WORD, EXIT
9:      .long DROP, EXIT

/* SD-PROBE ( -- ) Read-only inspection of MBR, GPT, BSD disklabel, and FAT signatures */
    head SD_PROBE_WORD, "SD-PROBE", docolon
        .long SD_INFO_WORD
        .long SD_STATE_WORD, DUP, ZEROEQUAL, QBRANCH, 1f
        .long DROP, EXIT
1:      .long FETCH, LIT, 0x53444F4B, EQUAL, QBRANCH, 12f
        .long BRANCH, 2f
12:     .long EXIT
2:      /* Read LBA 0 into SD_BUF0 */
        .long LIT, SD_BUF0, LIT, 0, SD_READ_WORD, QDUP, QBRANCH, 3f
        .long XSQUOTE
        .byte 14
        .ascii "LBA0 read err "
        .balign 4
        .long TYPE, DOT, CR_WORD, EXIT
3:      /* Check 0x55AA signature at offset 510..511 */
        .long LIT, SD_BUF0 + 510, CFETCH, LIT, 0x55, EQUAL
        .long LIT, SD_BUF0 + 511, CFETCH, LIT, 0xAA, EQUAL, ANDD, QBRANCH, 7f
        .long XSQUOTE
        .byte 18
        .ascii "LBA0: 0x55AA valid"
        .balign 4
        .long TYPE, CR_WORD
        /* Iterate 4 MBR partition entries at SD_BUF0 + 446 + i*16 */
        .long LIT, 4, LIT, 0, XDO
4:      .long LIT, SD_BUF0 + 446, II, LIT, 4, LSHIFT, PLUS  /* entry */
        .long DUP, LIT, 4, PLUS, CFETCH    /* ptype */
        .long DUP, QBRANCH, 6f             /* skip type == 0 */
        .long XSQUOTE
        .byte 3
        .ascii "  P"
        .balign 4
        .long TYPE
        .long II, ONEPLUS, UDOT
        .long XSQUOTE
        .byte 5
        .ascii "type="
        .balign 4
        .long TYPE
        .long DUP, DOT_HEX
        .long OVERR, LIT, 8, PLUS, FETCH   /* start_lba */
        .long XSQUOTE
        .byte 6
        .ascii "start="
        .balign 4
        .long TYPE
        .long DUP, UDOT
        .long XSQUOTE
        .byte 4
        .ascii "len="
        .balign 4
        .long TYPE
        .long ROT, LIT, 12, PLUS, FETCH, DUP, UDOT
        .long LIT, 11, RSHIFT, UDOT
        .long XSQUOTE
        .byte 2
        .ascii "MB"
        .balign 4
        .long TYPE, CR_WORD
        /* stack: ptype start_lba */
        /* Check GPT (0xEE) */
        .long OVERR, LIT, 0xEE, EQUAL, QBRANCH, 5f
        .long LIT, SD_BUF1, LIT, 1, SD_READ_WORD, ZEROEQUAL, QBRANCH, 5f
        .long LIT, SD_BUF1, DOT_GPT_HDR
5:      /* Check BSD slice (0xA5=FreeBSD, 0xA6=OpenBSD, 0xA9=NetBSD) */
        .long SWOP, DUP, LIT, 0xA5, EQUAL
        .long OVERR, LIT, 0xA6, EQUAL, ORR_WORD
        .long SWOP, LIT, 0xA9, EQUAL, ORR_WORD, QBRANCH, 51f
        /* stack: start_lba -> read start_lba + 1 for BSD disklabel */
        .long ONEPLUS, LIT, SD_BUF1, SWOP, SD_READ_WORD, ZEROEQUAL, QBRANCH, 52f
        .long LIT, SD_BUF1, DOT_BSD_LABEL, BRANCH, 52f
51:     .long DROP
52:     .long BRANCH, 61f
6:      .long TWODROP
61:     .long XLOOP, 4b
        /* Also check LBA 1 directly for dangerously-dedicated BSD disklabel */
        .long LIT, SD_BUF1, LIT, 1, SD_READ_WORD, ZEROEQUAL, QBRANCH, 8f
        .long LIT, SD_BUF1, DOT_BSD_LABEL, EXIT
7:      .long XSQUOTE
        .byte 35
        .ascii "LBA0: no 0x55AA (raw / unformatted)"
        .balign 4
        .long TYPE, CR_WORD
        /* Still check LBA 1 for raw BSD disklabel */
        .long LIT, SD_BUF1, LIT, 1, SD_READ_WORD, ZEROEQUAL, QBRANCH, 8f
        .long LIT, SD_BUF1, DOT_BSD_LABEL
8:      .long EXIT
