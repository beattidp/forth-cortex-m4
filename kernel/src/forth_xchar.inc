/* forth_xchar.inc -- Forth 2012 XCHAR (10/10 Base) & XCHAR-EXT (11/11 Ext)
 *
 * UTF-8 Unicode encoding (1..4 bytes per code point, U+0000..U+10FFFF).
 *
 * Base (10/10):
 *   X-SIZE, XC!+, XC!+?, XC,, XC-SIZE, XC@+, XCHAR+, XEMIT, XKEY, XKEY?
 * Ext  (11/11):
 *   +X/STRING, -TRAILING-GARBAGE, EKEY>XCHAR, X-WIDTH, XC-WIDTH,
 *   XCHAR-, XHOLD, X\STRING-  (+ CHAR, [CHAR], PARSE in forth_m4_high.inc)
 */

/* ===================================================================
 * Low-Level Thumb-2 UTF-8 Primitives
 * =================================================================== */

/* XC-SIZE ( xchar -- u ) Number of UTF-8 bytes (1..4) for Unicode code point */
    head XCSIZE, "XC-SIZE", docode
        cmp   tos, #0x80
        blo   1f
        cmp   tos, #0x800
        blo   2f
        movw  r1, #0xFFFF
        cmp   tos, r1
        bls   3f
        movs  tos, #4
        next
1:      movs  tos, #1
        next
2:      movs  tos, #2
        next
3:      movs  tos, #3
        next

/* X-SIZE ( xc-addr u1 -- u2 ) Byte length of first UTF-8 char at xc-addr */
    head XSIZE, "X-SIZE", docode
        ldr   r1, [psp], #4             /* r1 = xc-addr; tos = u1 */
        cmp   tos, #0
        beq   9f
        ldrb  r2, [r1]                  /* lead byte */
        cmp   r2, #0x80
        blo   1f
        and   r3, r2, #0xE0
        cmp   r3, #0xC0
        beq   2f
        and   r3, r2, #0xF0
        cmp   r3, #0xE0
        beq   3f
        and   r3, r2, #0xF8
        cmp   r3, #0xF0
        beq   4f
1:      movs  r2, #1
        b     5f
2:      movs  r2, #2
        b     5f
3:      movs  r2, #3
        b     5f
4:      movs  r2, #4
5:      cmp   r2, tos
        it    lo
        movlo tos, r2                   /* tos = min(expected, u1) */
9:      next

/* XC!+ ( xchar xc-addr1 -- xc-addr2 ) Encode xchar as UTF-8 at xc-addr1 */
    head XCSTOREPLUS, "XC!+", docode
        ldr   r1, [psp], #4             /* r1 = xchar; tos = xc-addr1 */
        cmp   r1, #0x80
        blo   1f
        cmp   r1, #0x800
        blo   2f
        movw  r2, #0xFFFF
        cmp   r1, r2
        bls   3f
        /* 4-byte UTF-8 */
        lsrs  r2, r1, #18
        and   r2, r2, #0x07
        orr   r2, r2, #0xF0
        strb  r2, [tos], #1
        lsrs  r2, r1, #12
        and   r2, r2, #0x3F
        orr   r2, r2, #0x80
        strb  r2, [tos], #1
        lsrs  r2, r1, #6
        and   r2, r2, #0x3F
        orr   r2, r2, #0x80
        strb  r2, [tos], #1
        and   r2, r1, #0x3F
        orr   r2, r2, #0x80
        strb  r2, [tos], #1
        next
1:      /* 1-byte ASCII */
        strb  r1, [tos], #1
        next
2:      /* 2-byte UTF-8 */
        lsrs  r2, r1, #6
        orr   r2, r2, #0xC0
        strb  r2, [tos], #1
        and   r2, r1, #0x3F
        orr   r2, r2, #0x80
        strb  r2, [tos], #1
        next
3:      /* 3-byte UTF-8 */
        lsrs  r2, r1, #12
        orr   r2, r2, #0xE0
        strb  r2, [tos], #1
        lsrs  r2, r1, #6
        and   r2, r2, #0x3F
        orr   r2, r2, #0x80
        strb  r2, [tos], #1
        and   r2, r1, #0x3F
        orr   r2, r2, #0x80
        strb  r2, [tos], #1
        next

/* XC@+ ( xc-addr1 -- xc-addr2 xchar ) Decode one UTF-8 char at xc-addr1 */
    head XCFETCHPLUS, "XC@+", docode
        mov   r1, tos                   /* r1 = xc-addr1 */
        ldrb  r2, [r1], #1              /* b0 */
        cmp   r2, #0x80
        blo   1f
        and   r3, r2, #0xE0
        cmp   r3, #0xC0
        beq   2f
        and   r3, r2, #0xF0
        cmp   r3, #0xE0
        beq   3f
        and   r3, r2, #0xF8
        cmp   r3, #0xF0
        beq   4f
1:      /* 1-byte ASCII or invalid lead */
        str   r1, [psp, #-4]!
        mov   tos, r2
        next
2:      /* 2-byte UTF-8 */
        and   r2, r2, #0x1F
        ldrb  r3, [r1], #1
        and   r3, r3, #0x3F
        orr   tos, r3, r2, lsl #6
        str   r1, [psp, #-4]!
        next
3:      /* 3-byte UTF-8 */
        and   r2, r2, #0x0F
        ldrb  r3, [r1], #1
        and   r3, r3, #0x3F
        orr   r2, r3, r2, lsl #6
        ldrb  r3, [r1], #1
        and   r3, r3, #0x3F
        orr   tos, r3, r2, lsl #6
        str   r1, [psp, #-4]!
        next
4:      /* 4-byte UTF-8 */
        and   r2, r2, #0x07
        ldrb  r3, [r1], #1
        and   r3, r3, #0x3F
        orr   r2, r3, r2, lsl #6
        ldrb  r3, [r1], #1
        and   r3, r3, #0x3F
        orr   r2, r3, r2, lsl #6
        ldrb  r3, [r1], #1
        and   r3, r3, #0x3F
        orr   tos, r3, r2, lsl #6
        str   r1, [psp, #-4]!
        next

/* XCHAR- ( xc-addr1 -- xc-addr2 ) Step backward by one UTF-8 character */
    head XCHARMINUS, "XCHAR-", docode
        movs  r1, #4                    /* max 4 bytes back */
1:      subs  tos, tos, #1
        ldrb  r2, [tos]
        and   r2, r2, #0xC0
        cmp   r2, #0x80                 /* continuation byte 10xxxxxx? */
        bne   2f
        subs  r1, r1, #1
        bne   1b
2:      next

/* XEMIT ( xchar -- ) Emit UTF-8 encoded bytes of xchar to console */
    head XEMIT_WORD, "XEMIT", docode
        sub   sp, sp, #8
        mov   r1, tos                   /* xchar */
        mov   r2, sp                    /* buf */
        cmp   r1, #0x80
        blo   1f
        cmp   r1, #0x800
        blo   2f
        movw  r3, #0xFFFF
        cmp   r1, r3
        bls   3f
        /* 4-byte */
        lsrs  r3, r1, #18
        and   r3, r3, #0x07
        orr   r3, r3, #0xF0
        strb  r3, [r2, #0]
        lsrs  r3, r1, #12
        and   r3, r3, #0x3F
        orr   r3, r3, #0x80
        strb  r3, [r2, #1]
        lsrs  r3, r1, #6
        and   r3, r3, #0x3F
        orr   r3, r3, #0x80
        strb  r3, [r2, #2]
        and   r3, r1, #0x3F
        orr   r3, r3, #0x80
        strb  r3, [r2, #3]
        movs  r3, #4
        b     4f
1:      strb  r1, [r2, #0]
        movs  r3, #1
        b     4f
2:      lsrs  r3, r1, #6
        orr   r3, r3, #0xC0
        strb  r3, [r2, #0]
        and   r3, r1, #0x3F
        orr   r3, r3, #0x80
        strb  r3, [r2, #1]
        movs  r3, #2
        b     4f
3:      lsrs  r3, r1, #12
        orr   r3, r3, #0xE0
        strb  r3, [r2, #0]
        lsrs  r3, r1, #6
        and   r3, r3, #0x3F
        orr   r3, r3, #0x80
        strb  r3, [r2, #1]
        and   r3, r1, #0x3F
        orr   r3, r3, #0x80
        strb  r3, [r2, #2]
        movs  r3, #3
4:      mov   r8, r2
        mov   r9, r3
5:      ldrb  r0, [r8], #1
        push  {r1-r3, lr}
        bl    forth_tx_char
        pop   {r1-r3, lr}
        subs  r9, r9, #1
        bne   5b
        add   sp, sp, #8
        ldr   tos, [psp], #4
        next

/* XC-WIDTH ( xchar -- n ) Display column width (0=ctrl/combining, 2=wide, 1=normal) */
    head XCWIDTH, "XC-WIDTH", docode
        cmp   tos, #0x20
        blo   0f
        cmp   tos, #0x7F
        beq   0f
        /* Combining Diacritical Marks U+0300..U+036F */
        movw  r1, #0x0300
        cmp   tos, r1
        blo   1f
        movw  r1, #0x036F
        cmp   tos, r1
        bls   0f
        /* Hangul Jamo U+1100..U+115F */
        movw  r1, #0x1100
        cmp   tos, r1
        blo   1f
        movw  r1, #0x115F
        cmp   tos, r1
        bls   2f
        /* CJK Radicals / Ideographs U+2E80..U+9FFF */
        movw  r1, #0x2E80
        cmp   tos, r1
        blo   1f
        movw  r1, #0x9FFF
        cmp   tos, r1
        bls   2f
        /* Hangul Syllables U+AC00..U+D7A3 */
        movw  r1, #0xAC00
        cmp   tos, r1
        blo   1f
        movw  r1, #0xD7A3
        cmp   tos, r1
        bls   2f
        /* CJK Compatibility Ideographs U+F900..U+FAFF */
        movw  r1, #0xF900
        cmp   tos, r1
        blo   1f
        movw  r1, #0xFAFF
        cmp   tos, r1
        bls   2f
        /* Fullwidth Forms U+FF01..U+FF60 */
        movw  r1, #0xFF01
        cmp   tos, r1
        blo   1f
        movw  r1, #0xFF60
        cmp   tos, r1
        bls   2f
        /* Emoji & Symbols U+1F300..U+1FAFF */
        mov32 r1, 0x1F300
        cmp   tos, r1
        blo   1f
        mov32 r1, 0x1FAFF
        cmp   tos, r1
        bls   2f
1:      movs  tos, #1
        next
0:      movs  tos, #0
        next
2:      movs  tos, #2
        next

/* ===================================================================
 * High-Level XCHAR & XCHAR-EXT Words
 * =================================================================== */

/* XC!+? ( xchar xc-addr1 u1 -- xc-addr2 u2 flag ) Store xchar if space allows */
    head XCSTOREPLUSQ, "XC!+?", docolon
        .long LIT, 2, PICK_WORD, XCSIZE    /* xchar addr u need */
        .long TWODUP, LESS, QBRANCH, 1f
        /* u < need -> no room */
        .long DROP, ROT, DROP, FALSE_WORD, EXIT
1:      /* Fits: encode and subtract need from u */
        .long TOR                       /* xchar addr u  R: need */
        .long TOR                       /* xchar addr    R: need u */
        .long XCSTOREPLUS               /* addr2         R: need u */
        .long RFROM, RFROM, MINUS       /* addr2 u2 */
        .long TRUE_WORD, EXIT

/* XC, ( xchar -- ) Compile UTF-8 xchar into dictionary */
    head XCCOMMA, "XC,", docolon
        .long HERE_WORD, XCSTOREPLUS, DP_WORD, STORE, EXIT

/* XCHAR+ ( xc-addr1 -- xc-addr2 ) Advance pointer by one UTF-8 character */
    head XCHARPLUS, "XCHAR+", docolon
        .long DUP, LIT, 4, XSIZE, PLUS, EXIT

/* XKEY? ( -- flag ) True if a console key byte is available */
    head XKEYQ, "XKEY?", docolon
        .long QUERYKEY, EXIT

/* XKEY ( -- xchar ) Read one UTF-8 character from console */
    head XKEY_WORD, "XKEY", docolon
        .long KEY                       /* b0 */
        .long DUP, LIT, 0x80, ULESS, QBRANCH, 1f
        .long EXIT
1:      .long DUP, LIT, 0xE0, ANDD, LIT, 0xC0, EQUAL, QBRANCH, 2f
        .long LIT, 0x1F, ANDD, LIT, 6, LSHIFT
        .long KEY, LIT, 0x3F, ANDD, ORR_WORD, EXIT
2:      .long DUP, LIT, 0xF0, ANDD, LIT, 0xE0, EQUAL, QBRANCH, 3f
        .long LIT, 0x0F, ANDD, LIT, 6, LSHIFT
        .long KEY, LIT, 0x3F, ANDD, ORR_WORD, LIT, 6, LSHIFT
        .long KEY, LIT, 0x3F, ANDD, ORR_WORD, EXIT
3:      .long DUP, LIT, 0xF8, ANDD, LIT, 0xF0, EQUAL, QBRANCH, 4f
        .long LIT, 0x07, ANDD, LIT, 6, LSHIFT
        .long KEY, LIT, 0x3F, ANDD, ORR_WORD, LIT, 6, LSHIFT
        .long KEY, LIT, 0x3F, ANDD, ORR_WORD, LIT, 6, LSHIFT
        .long KEY, LIT, 0x3F, ANDD, ORR_WORD, EXIT
4:      .long EXIT

/* +X/STRING ( xc-addr1 u1 -- xc-addr2 u2 ) Step forward by one UTF-8 char */
    head PLUSXSTRING, "+X/STRING", docolon
        .long TWODUP, XSIZE, SLASHSTRING, EXIT

/* X\STRING- ( xc-addr u1 -- xc-addr u2 ) Remove last UTF-8 char from string */
    head XSTRINGMINUS, "X\\STRING-", docolon
        .long DUP, ZEROEQUAL, QBRANCH, 1f
        .long EXIT
1:      .long OVERR, PLUS, XCHARMINUS, OVERR, MINUS
        .long LIT, 0, MAX_WORD, EXIT

/* -TRAILING-GARBAGE ( xc-addr u1 -- xc-addr u2 ) Strip incomplete trailing UTF-8 sequence */
    head DASHTRGARB, "-TRAILING-GARBAGE", docolon
        .long DUP, ZEROEQUAL, QBRANCH, 1f
        .long EXIT
1:      .long TWODUP, PLUS, XCHARMINUS  /* addr u1 last */
        .long DUP, LIT, 2, PICK_WORD, ULESS, QBRANCH, 2f
        /* last < addr -> entire buffer was continuation bytes */
        .long TWODROP, LIT, 0, EXIT
2:      /* avail = (addr + u1) - last; exp = X-SIZE(last, 4) */
        .long DUP, LIT, 4, XSIZE        /* addr u1 last exp */
        .long LIT, 3, PICK_WORD, LIT, 3, PICK_WORD, PLUS, LIT, 2, PICK_WORD, MINUS
        /* stack: addr u1 last exp avail */
        .long SWOP, ULESS, QBRANCH, 3f
        /* avail < exp -> truncate to (last - addr) */
        .long NIP, OVERR, MINUS, EXIT
3:      .long DROP, EXIT

/* X-WIDTH ( xc-addr u -- n ) Total display column width of UTF-8 string */
    head XWIDTH, "X-WIDTH", docolon
        .long LIT, 0, TOR               /* R: width = 0 */
1:      .long DUP, LIT, 0, GREATER, QBRANCH, 2f
        .long OVERR, XCFETCHPLUS        /* addr u addr2 xchar */
        .long XCWIDTH, RFROM, PLUS, TOR /* addr u addr2 */
        .long LIT, 2, PICK_WORD, MINUS     /* addr u step */
        .long SLASHSTRING, BRANCH, 1b
2:      .long TWODROP, RFROM, EXIT

/* XHOLD ( xchar -- ) Prepend UTF-8 bytes of xchar into pictured numeric buffer */
    head XHOLD_WORD, "XHOLD", docolon
        .long DUP, LIT, 0x80, ULESS, QBRANCH, 1f
        .long HOLD, EXIT
1:      .long DUP, LIT, 0x800, ULESS, QBRANCH, 2f
        .long DUP, LIT, 0x3F, ANDD, LIT, 0x80, ORR_WORD, HOLD
        .long LIT, 6, RSHIFT, LIT, 0xC0, ORR_WORD, HOLD, EXIT
2:      .long DUP, LIT, 0x10000, ULESS, QBRANCH, 3f
        .long DUP, LIT, 0x3F, ANDD, LIT, 0x80, ORR_WORD, HOLD
        .long DUP, LIT, 6, RSHIFT, LIT, 0x3F, ANDD, LIT, 0x80, ORR_WORD, HOLD
        .long LIT, 12, RSHIFT, LIT, 0xE0, ORR_WORD, HOLD, EXIT
3:      .long DUP, LIT, 0x3F, ANDD, LIT, 0x80, ORR_WORD, HOLD
        .long DUP, LIT, 6, RSHIFT, LIT, 0x3F, ANDD, LIT, 0x80, ORR_WORD, HOLD
        .long DUP, LIT, 12, RSHIFT, LIT, 0x3F, ANDD, LIT, 0x80, ORR_WORD, HOLD
        .long LIT, 18, RSHIFT, LIT, 0x07, ANDD, LIT, 0xF0, ORR_WORD, HOLD, EXIT

/* EKEY>XCHAR ( u -- xchar true | u false ) Convert event code to Unicode xchar */
    head EKEYTOXCHAR, "EKEY>XCHAR", docolon
        .long DUP, LIT, 0x110000, ULESS, QBRANCH, 1f
        .long TRUE_WORD, EXIT
1:      .long FALSE_WORD, EXIT
