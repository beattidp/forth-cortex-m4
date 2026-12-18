/* forth_file.inc -- ANS Forth 94 / Forth 2012 FILE (21/21) & FILE-EXT (8/8)
 *
 * Built on forth_fat32.inc over the shared SD HAL (Olimex E407 SDIO & P407 SPI3).
 *
 * FILE Base (21/21):
 *   (, BIN, CLOSE-FILE, CREATE-FILE, DELETE-FILE, FILE-POSITION, FILE-SIZE,
 *   INCLUDE-FILE, INCLUDED, OPEN-FILE, R/O, R/W, READ-FILE, READ-LINE,
 *   REPOSITION-FILE, RESIZE-FILE, S", SOURCE-ID, W/O, WRITE-FILE, WRITE-LINE
 * FILE-EXT (8/8):
 *   FILE-STATUS, FLUSH-FILE, INCLUDE, REFILL, RENAME-FILE, REQUIRE, REQUIRED, S\"
 * Utilities:
 *   FAT-MOUNT, FAT-FORMAT, DIR
 */

#include "forth_fat32.inc"

/* ===================================================================
 * FAT32 Volume Utilities (FAT-MOUNT, FAT-FORMAT, DIR)
 * =================================================================== */

/* FAT-MOUNT ( -- ior ) Mount FAT32 partition on microSD card */
    head FAT_MOUNT_WORD, "FAT-MOUNT", docode
        str   tos, [psp, #-4]!
        push  {r4-r7, lr}
        bl    fat_mount
        pop   {r4-r7, lr}
        next

/* FAT-FORMAT ( -- ior ) Format microSD card with clean MBR + FAT32 */
    head FAT_FORMAT_WORD, "FAT-FORMAT", docode
        str   tos, [psp, #-4]!
        push  {r4-r7, lr}
        bl    fat_format
        pop   {r4-r7, lr}
        next

/* DIR ( -- ) List files in FAT32 root directory */
    head DIR_WORD, "DIR", docode
        push  {r0, r4-r7, lr}
        bl    fat_ensure_mounted
        cmp   r0, #0
        bne   9f
        mov32 r0, FAT_VOL
        ldr   r4, [r0, #FV_ROOT_CLUS]
        ldr   r5, [r0, #FV_SPC]
1:      mov   r0, r4
        bl    fat_clus_to_lba
        mov   r6, r0
        movs  r7, #0
2:      adds  r0, r6, r7
        mov32 r1, FAT_SEC_BUF
        bl    sd_read_sector
        cmp   r0, #0
        bne   9f
        movs  r8, #0
3:      mov32 r9, FAT_SEC_BUF
        adds  r9, r9, r8
        ldrb  r0, [r9, #0]
        cmp   r0, #0x00
        beq   9f
        cmp   r0, #0xE5
        beq   4f
        ldrb  r0, [r9, #11]
        tst   r0, #0x08
        bne   4f
        /* Print 8.3 name */
        movs  r10, #0
31:     ldrb  r0, [r9, r10]
        push  {r1-r3, lr}
        bl    forth_tx_char
        pop   {r1-r3, lr}
        adds  r10, r10, #1
        cmp   r10, #8
        bne   32f
        movs  r0, #'.'
        push  {r1-r3, lr}
        bl    forth_tx_char
        pop   {r1-r3, lr}
32:     cmp   r10, #11
        blo   31b
        movs  r0, #13
        push  {r1-r3, lr}
        bl    forth_tx_char
        pop   {r1-r3, lr}
        movs  r0, #10
        push  {r1-r3, lr}
        bl    forth_tx_char
        pop   {r1-r3, lr}
4:      adds  r8, r8, #32
        cmp   r8, #512
        blo   3b
        adds  r7, r7, #1
        cmp   r7, r5
        blo   2b
        mov   r0, r4
        bl    fat_get_entry
        mov   r4, r0
        mov32 r1, 0x0FFFFFF8
        cmp   r4, r1
        blo   1b
9:      pop   {r0, r4-r7, lr}
        next

/* ===================================================================
 * File Access Methods (R/O, W/O, R/W, BIN)
 * =================================================================== */

    head RO_WORD, "R/O", docon
        .long 2

    head WO_WORD, "W/O", docon
        .long 4

    head RW_WORD, "R/W", docon
        .long 6

    head BIN_WORD, "BIN", docolon
        .long LIT, 8, ORR_WORD, EXIT

/* ===================================================================
 * FILE Primitives (OPEN, CREATE, CLOSE, FLUSH, READ, WRITE, POSITION,
 *                  SIZE, REPOSITION, RESIZE, DELETE, RENAME, STATUS)
 * =================================================================== */

/* OPEN-FILE ( c-addr u fam -- fileid ior ) */
    head OPEN_FILE, "OPEN-FILE", docode
        mov   r2, tos                   /* fam */
        ldr   r1, [psp], #4             /* u */
        ldr   r0, [psp]                 /* c-addr (keep slot for fileid) */
        push  {r4-r7, lr}
        bl    fat_open                  /* r0 = fid, r1 = ior */
        pop   {r4-r7, lr}
        str   r0, [psp]                 /* fileid */
        mov   tos, r1                   /* ior */
        next

/* CREATE-FILE ( c-addr u fam -- fileid ior ) */
    head CREATE_FILE, "CREATE-FILE", docode
        mov   r2, tos                   /* fam */
        ldr   r1, [psp], #4             /* u */
        ldr   r0, [psp]                 /* c-addr */
        push  {r4-r7, lr}
        bl    fat_create                /* r0 = fid, r1 = ior */
        pop   {r4-r7, lr}
        str   r0, [psp]
        mov   tos, r1
        next

/* CLOSE-FILE ( fileid -- ior ) */
    head CLOSE_FILE, "CLOSE-FILE", docode
        push  {r4-r7, lr}
        bl    fat_close
        pop   {r4-r7, lr}
        next

/* FLUSH-FILE ( fileid -- ior ) */
    head FLUSH_FILE, "FLUSH-FILE", docode
        push  {r4-r7, lr}
        bl    fat_fd_ptr
        cmp   r0, #0
        beq   1f
        bl    fat_update_entry
        pop   {r4-r7, lr}
        next
1:      mov   r0, #-37
        pop   {r4-r7, lr}
        next

/* READ-FILE ( c-addr u1 fileid -- u2 ior ) */
    head READ_FILE, "READ-FILE", docode
        mov   r2, tos                   /* fileid */
        ldr   r1, [psp], #4             /* u1 */
        ldr   r0, [psp]                 /* c-addr */
        push  {r4-r7, lr}
        bl    fat_read                  /* r0 = actual, r1 = ior */
        pop   {r4-r7, lr}
        str   r0, [psp]                 /* u2 */
        mov   tos, r1                   /* ior */
        next

/* WRITE-FILE ( c-addr u fileid -- ior ) */
    head WRITE_FILE, "WRITE-FILE", docode
        mov   r2, tos                   /* fileid */
        ldr   r1, [psp], #4             /* u */
        ldr   r0, [psp], #4             /* c-addr */
        push  {r4-r7, lr}
        bl    fat_write                 /* r0 = ior */
        pop   {r4-r7, lr}
        next

/* READ-LINE ( c-addr u1 fileid -- u2 flag ior ) */
    head READ_LINE, "READ-LINE", docode
        mov   r2, tos                   /* fileid */
        ldr   r1, [psp]                 /* u1 */
        ldr   r0, [psp, #4]             /* c-addr */
        push  {r4-r7, lr}
        bl    fat_read_line             /* r0 = u2, r1 = flag, r2 = ior */
        pop   {r4-r7, lr}
        str   r0, [psp, #4]             /* u2 */
        str   r1, [psp]                 /* flag */
        mov   tos, r2                   /* ior */
        next

/* WRITE-LINE ( c-addr u fileid -- ior ) */
    head WRITE_LINE, "WRITE-LINE", docolon
        .long DUP, TOR, WRITE_FILE, QDUP, QBRANCH, 1f
        .long RFROM, DROP, EXIT
1:      .long XSQUOTE
        .byte 2
        .ascii "\r\n"
        .balign 4
        .long RFROM, WRITE_FILE, EXIT

/* FILE-POSITION ( fileid -- ud ior ) */
    head FILE_POSITION, "FILE-POSITION", docode
        push  {r4-r7, lr}
        bl    fat_fd_ptr
        pop   {r4-r7, lr}
        cmp   r0, #0
        beq   1f
        ldr   r1, [r0, #FD_POS]
        str   r1, [psp, #-4]!           /* ud_lo */
        movs  r1, #0
        str   r1, [psp, #-4]!           /* ud_hi = 0 */
        movs  tos, #0                   /* ior = 0 */
        next
1:      movs  r1, #0
        str   r1, [psp, #-4]!
        str   r1, [psp, #-4]!
        mov   tos, #-37
        next

/* FILE-SIZE ( fileid -- ud ior ) */
    head FILE_SIZE, "FILE-SIZE", docode
        push  {r4-r7, lr}
        bl    fat_fd_ptr
        pop   {r4-r7, lr}
        cmp   r0, #0
        beq   1f
        ldr   r1, [r0, #FD_SIZE]
        str   r1, [psp, #-4]!           /* ud_lo */
        movs  r1, #0
        str   r1, [psp, #-4]!           /* ud_hi = 0 */
        movs  tos, #0
        next
1:      movs  r1, #0
        str   r1, [psp, #-4]!
        str   r1, [psp, #-4]!
        mov   tos, #-37
        next

/* REPOSITION-FILE ( ud fileid -- ior ) */
    head REPOSITION_FILE, "REPOSITION-FILE", docode
        ldr   r1, [psp], #4             /* ud_hi */
        ldr   r2, [psp], #4             /* ud_lo */
        cmp   r1, #0
        bne   1f
        push  {r2, r4-r7, lr}
        bl    fat_fd_ptr
        pop   {r2, r4-r7, lr}
        cmp   r0, #0
        beq   1f
        str   r2, [r0, #FD_POS]
        movs  tos, #0
        next
1:      mov   tos, #-37
        next

/* RESIZE-FILE ( ud fileid -- ior ) */
    head RESIZE_FILE, "RESIZE-FILE", docode
        ldr   r1, [psp], #4             /* ud_hi */
        ldr   r2, [psp], #4             /* ud_lo */
        cmp   r1, #0
        bne   1f
        mov   r1, tos                   /* fid */
        mov   r0, r2                    /* new_size */
        push  {r4-r7, lr}
        bl    fat_resize
        pop   {r4-r7, lr}
        next
1:      mov   tos, #-37
        next

/* DELETE-FILE ( c-addr u -- ior ) */
    head DELETE_FILE, "DELETE-FILE", docode
        mov   r1, tos                   /* u */
        ldr   r0, [psp], #4             /* c-addr */
        push  {r4-r7, lr}
        bl    fat_delete
        pop   {r4-r7, lr}
        next

/* RENAME-FILE ( c-addr1 u1 c-addr2 u2 -- ior ) */
    head RENAME_FILE, "RENAME-FILE", docode
        mov   r3, tos                   /* u2 */
        ldr   r2, [psp], #4             /* c-addr2 */
        ldr   r1, [psp], #4             /* u1 */
        ldr   r0, [psp], #4             /* c-addr1 */
        push  {r4-r7, lr}
        bl    fat_rename
        pop   {r4-r7, lr}
        next

/* FILE-STATUS ( c-addr u -- x ior ) */
    head FILE_STATUS, "FILE-STATUS", docode
        mov   r1, tos                   /* u */
        ldr   r0, [psp]                 /* c-addr (keep slot for x) */
        push  {r4-r7, lr}
        bl    fat_status                /* r0 = attr, r1 = ior */
        pop   {r4-r7, lr}
        str   r0, [psp]                 /* x */
        mov   tos, r1                   /* ior */
        next

/* ===================================================================
 * INCLUDE-FILE, INCLUDED, INCLUDE, REQUIRED, REQUIRE
 * =================================================================== */

/* (INC-LOOP) ( -- ) Interpret lines from current SOURCE-ID until EOF */
    head INC_LOOP, "(INC-LOOP)", docolon
1:      .long REFILL_WORD, QBRANCH, 2f
        .long SOURCE, INTERPRET
        .long BRANCH, 1b
2:      .long EXIT

/* INCLUDE-FILE ( i*x fileid -- j*x ) Interpret open file, close, restore source */
    head INCLUDE_FILE, "INCLUDE-FILE", docolon
        .long TICKSOURCE, TWOFETCH, TOR, TOR
        .long TOIN, FETCH, TOR
#if ENABLE_BLOCK
        .long BLK_WORD, FETCH, TOR
        .long LIT, 0, BLK_WORD, STORE
#endif
        .long SRCID_WORD, FETCH, TOR
        .long DUP, SRCID_WORD, STORE    /* R: src_addr src_len >in [blk] prev_srcid */
        .long TOR                       /* R: ... fileid */
        .long LIT, INC_LOOP, CATCH_WORD /* ior */
        .long RFROM, CLOSE_FILE, DROP   /* close fileid regardless of exception */
        .long RFROM, SRCID_WORD, STORE
#if ENABLE_BLOCK
        .long RFROM, BLK_WORD, STORE
#endif
        .long RFROM, TOIN, STORE
        .long RFROM, RFROM, TICKSOURCE, TWOSTORE
        .long THROW_WORD, EXIT

/* (REQ-CHECK) ( c-addr u -- flag ) True if filename already in FILE_REQ_LIST */
    head REQ_CHECK, "(REQ-CHECK)", docode
        ldr   r1, [psp], #4             /* r1 = c-addr, r0 = u */
        mov   r2, tos                   /* len */
        cmp   r2, #30
        it    hi
        movhi r2, #30
        push  {r4-r7, lr}
        mov   r4, r1                    /* c-addr */
        mov   r5, r2                    /* len */
        bl    fat_ensure_reset
        mov32 r6, FILE_REQ_LIST
        movs  r7, #16
1:      ldrb  r0, [r6, #0]
        cmp   r0, #0
        beq   8f
        cmp   r0, r5
        bne   3f
        movs  r1, #0
2:      ldrb  r2, [r6, r1]              /* skip count at +0 -> use +1 */
        adds  r3, r6, #1
        ldrb  r2, [r3, r1]
        ldrb  r3, [r4, r1]
        cmp   r2, r3
        bne   3f
        adds  r1, r1, #1
        cmp   r1, r5
        blo   2b
        mvn   tos, #0                   /* TRUE: already included */
        pop   {r4-r7, lr}
        next
3:      adds  r6, r6, #32
        subs  r7, r7, #1
        bne   1b
8:      movs  tos, #0                   /* FALSE */
        pop   {r4-r7, lr}
        next

/* (REQ-ADD) ( c-addr u -- ) Record filename in FILE_REQ_LIST if not present */
    head REQ_ADD, "(REQ-ADD)", docode
        ldr   r1, [psp], #4             /* c-addr */
        mov   r2, tos                   /* len */
        ldr   tos, [psp], #4            /* refill TOS */
        cmp   r2, #30
        it    hi
        movhi r2, #30
        push  {r0, r4-r7, lr}
        mov   r4, r1
        mov   r5, r2
        bl    fat_ensure_reset
        mov32 r6, FILE_REQ_LIST
        movs  r7, #16
1:      ldrb  r0, [r6, #0]
        cmp   r0, #0
        beq   2f
        adds  r6, r6, #32
        subs  r7, r7, #1
        bne   1b
        b     9f
2:      strb  r5, [r6, #0]
        adds  r1, r6, #1
        movs  r2, #0
3:      cmp   r2, r5
        bhs   9f
        ldrb  r3, [r4, r2]
        strb  r3, [r1, r2]
        adds  r2, r2, #1
        b     3b
9:      pop   {r0, r4-r7, lr}
        next

/* INCLUDED ( i*x c-addr u -- j*x ) Open and include file by name */
    head INCLUDED_WORD, "INCLUDED", docolon
        .long TWODUP, REQ_ADD
        .long RO_WORD, OPEN_FILE, THROW_WORD
        .long INCLUDE_FILE, EXIT

/* INCLUDE ( i*x "<spaces>name" -- j*x ) Parse filename and include it */
    head INCLUDE_WORD, "INCLUDE", docolon
        .long BL_WORD, WORD, COUNT, INCLUDED_WORD, EXIT

/* REQUIRED ( i*x c-addr u -- j*x ) Include file only if not yet included */
    head REQUIRED_WORD, "REQUIRED", docolon
        .long TWODUP, REQ_CHECK, QBRANCH, 1f
        .long TWODROP, EXIT
1:      .long INCLUDED_WORD, EXIT

/* REQUIRE ( i*x "<spaces>name" -- j*x ) Parse filename and include if not yet included */
    head REQUIRE_WORD, "REQUIRE", docolon
        .long BL_WORD, WORD, COUNT, REQUIRED_WORD, EXIT

/* ===================================================================
 * Forth 2012 FILE-EXT: S\" (Escaped String Literal)
 * =================================================================== */

/* (PARSE-S\") ( dst -- u ) Parse escaped string from SOURCE/>IN into dst */
    head PARSE_BSQ, "(PARSE-S\\\")", docode
        push  {r4-r6, r8-r11, lr}
        mov   r4, tos                   /* dst */
        movs  r5, #0                    /* out_len */
        /* Load SOURCE (addr = [up+20], len = [up+24]) and >IN ([up+4]) */
        ldr   r6, [up, #20]             /* src_base */
        ldr   r1, [up, #24]             /* src_len */
        ldr   r8, [up, #4]              /* >IN */
1:      cmp   r8, r1
        bhs   9f                        /* end of line */
        ldrb  r9, [r6, r8]
        adds  r8, r8, #1
        cmp   r9, #'\"'
        beq   9f                        /* closing quote */
        cmp   r9, #'\\'
        bne   8f
        /* Backslash escape */
        cmp   r8, r1
        bhs   9f
        ldrb  r9, [r6, r8]
        adds  r8, r8, #1
        cmp   r9, #'a'
        it    eq
        moveq r9, #7
        beq   8f
        cmp   r9, #'b'
        it    eq
        moveq r9, #8
        beq   8f
        cmp   r9, #'e'
        it    eq
        moveq r9, #27
        beq   8f
        cmp   r9, #'f'
        it    eq
        moveq r9, #12
        beq   8f
        cmp   r9, #'l'
        it    eq
        moveq r9, #10
        beq   8f
        cmp   r9, #'n'
        it    eq
        moveq r9, #10
        beq   8f
        cmp   r9, #'q'
        it    eq
        moveq r9, #'\"'
        beq   8f
        cmp   r9, #'r'
        it    eq
        moveq r9, #13
        beq   8f
        cmp   r9, #'t'
        it    eq
        moveq r9, #9
        beq   8f
        cmp   r9, #'v'
        it    eq
        moveq r9, #11
        beq   8f
        cmp   r9, #'z'
        it    eq
        moveq r9, #0
        beq   8f
        cmp   r9, #'m'
        bne   2f
        /* \m -> CR LF */
        movs  r9, #13
        strb  r9, [r4, r5]
        adds  r5, r5, #1
        movs  r9, #10
        b     8f
2:      cmp   r9, #'x'
        bne   8f                        /* \" \\ or literal char */
        /* \xHH: parse 2 hex digits */
        adds  r10, r8, #2
        cmp   r10, r1
        bhi   8f
        ldrb  r10, [r6, r8]
        adds  r8, r8, #1
        bl    .Lhex_nib
        mov   r11, r10
        ldrb  r10, [r6, r8]
        adds  r8, r8, #1
        bl    .Lhex_nib
        orr   r9, r10, r11, lsl #4
8:      strb  r9, [r4, r5]
        adds  r5, r5, #1
        cmp   r5, #250
        blo   1b
9:      str   r8, [up, #4]              /* update >IN */
        mov   tos, r5                   /* return u */
        pop   {r4-r6, r8-r11, lr}
        next

.Lhex_nib:
        cmp   r10, #'0'
        blo   .Lhn_z
        cmp   r10, #'9'
        bls   .Lhn_d
        orr   r10, r10, #0x20           /* lowercase */
        cmp   r10, #'a'
        blo   .Lhn_z
        cmp   r10, #'f'
        bhi   .Lhn_z
        subs  r10, r10, #('a' - 10)
        bx    lr
.Lhn_d: subs  r10, r10, #'0'
        bx    lr
.Lhn_z: movs  r10, #0
        bx    lr

/* S\" ( "ccc<quote>" -- c-addr u ) Forth 2012 escaped string literal */
    immed SBSQUOTE, "S\\\"", docolon
        .long STATE_WORD, FETCH, QBRANCH, 1f
        /* Compile mode: emit XSQUOTE + counted string + align */
        .long LIT, XSQUOTE, COMMAXT
        .long HERE_WORD, ONEPLUS, PARSE_BSQ     /* u */
        .long DUP, HERE_WORD, CSTORE
        .long ONEPLUS, ALLOT_WORD, ALIGN_WORD, EXIT
1:      /* Interpret mode: store into PAD + 128 */
        .long PAD_WORD, LIT, 128, PLUS, DUP, PARSE_BSQ, EXIT

    .ltorg
