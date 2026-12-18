/* forth_tools.inc -- ANS Forth 94 / Forth 2012 TOOLS (5/5 Base) & TOOLS-EXT (without ASSEMBLER)
 *
 * Already in forth_m4_prim.inc / forth_m4_high.inc:
 *   Base: ?, WORDS
 *   Ext : BYE, STATE
 * Added here:
 *   Base: .S, DUMP, SEE
 *   Ext : AHEAD, CS-PICK, CS-ROLL, FORGET, N>R, NR>,
 *         NAME>COMPILE, NAME>INTERPRET, NAME>STRING,
 *         SYNONYM, TRAVERSE-WORDLIST,
 *         [DEFINED], [ELSE], [IF], [THEN], [UNDEFINED]
 */

/* ===================================================================
 * Low-Level Thumb-2 Primitives (CS-PICK, CS-ROLL, N>R, NR>, DECODE-BL)
 * =================================================================== */

/* CS-PICK ( xu .. x0 u -- xu .. x0 xu ) Copy u-th control-flow/data stack item */
    head CSPICK, "CS-PICK", docode
        ldr   tos, [psp, tos, lsl #2]
        next

/* CS-ROLL ( xu .. x0 u -- x(u-1) .. x0 xu ) Rotate u-th item to top */
    head CSROLL, "CS-ROLL", docode
        cmp   tos, #0
        beq   2f
        ldr   r1, [psp, tos, lsl #2]    /* r1 = x_u */
        mov   r2, tos                   /* k = u */
1:      subs  r3, r2, #1                /* k - 1 */
        ldr   r8, [psp, r3, lsl #2]
        str   r8, [psp, r2, lsl #2]
        mov   r2, r3
        cmp   r2, #0
        bne   1b
        adds  psp, psp, #4
        mov   tos, r1
        next
2:      ldr   tos, [psp], #4
        next

/* N>R ( i*x +n -- ) ( R: -- j*x +n ) Move n items + count to return stack */
    head NTOR, "N>R", docode
        mov   r1, tos                   /* r1 = n */
        mov   r2, tos                   /* counter */
1:      cmp   r2, #0
        beq   2f
        ldr   r3, [psp], #4
        str   r3, [rsp, #-4]!
        subs  r2, r2, #1
        b     1b
2:      str   r1, [rsp, #-4]!
        ldr   tos, [psp], #4
        next

/* NR> ( -- i*x +n ) ( R: j*x +n -- ) Restore n items + count from return stack */
    head NRFROM, "NR>", docode
        str   tos, [psp, #-4]!
        ldr   r1, [rsp], #4             /* r1 = n */
        mov   r2, r1
1:      cmp   r2, #0
        beq   2f
        ldr   r3, [rsp], #4
        str   r3, [psp, #-4]!
        subs  r2, r2, #1
        b     1b
2:      mov   tos, r1
        next

/* DECODE-BL ( xt -- target_even | 0 )
 * Decode Thumb-2 BL at (xt & ~1), following RAM trampoline table if needed.
 * Returns 0 if instruction at CFA is not a Thumb-2 BL (i.e. docode primitive).
 */
    head DECODEBL, "DECODE-BL", docode
        bic   r1, tos, #1               /* r1 = aligned CFA */
        ldrh  r2, [r1, #0]              /* hw1 */
        ldrh  r3, [r1, #2]              /* hw2 */
        movw  r8, #0xF800
        and   r9, r2, r8
        cmp   r9, #0xF000
        bne   9f
        movw  r8, #0xD000
        and   r9, r3, r8
        cmp   r9, #0xD000
        bne   9f
        /* Decode 25-bit signed BL offset: S:I1:I2:imm10:imm11:0 */
        ubfx  r8, r2, #10, #1           /* S */
        ubfx  r9, r3, #13, #1           /* J1 */
        ubfx  r10, r3, #11, #1          /* J2 */
        eor   r9, r9, r8
        eor   r9, r9, #1                /* I1 = !(J1 ^ S) */
        eor   r10, r10, r8
        eor   r10, r10, #1              /* I2 = !(J2 ^ S) */
        ubfx  r11, r2, #0, #10          /* imm10 */
        ubfx  r12, r3, #0, #11          /* imm11 */
        lsl   r12, r12, #1
        orr   r12, r12, r11, lsl #12
        orr   r12, r12, r10, lsl #22
        orr   r12, r12, r9, lsl #23
        orr   r12, r12, r8, lsl #24
        sbfx  r12, r12, #0, #25         /* sign-extend 25-bit offset */
        adds  r1, r1, #4
        adds  r1, r1, r12               /* target address (even) */
        /* If target is in RAM trampoline table (0x20001000..0x2000103F), deref [target+4] */
        mov32 r8, 0x20001000
        subs  r9, r1, r8
        cmp   r9, #0x40
        bhs   1f
        ldr   r1, [r1, #4]
        bic   r1, r1, #1
1:      mov   tos, r1
        next
9:      movs  tos, #0
        next

/* ===================================================================
 * Formatting Helpers (.HEX2, .HEX8, XT>NFA)
 * =================================================================== */

/* .HEX2 ( u -- ) Print low byte as 2 uppercase hex digits */
    head DOTHEX2, ".HEX2", docolon
        .long BASE_WORD, FETCH, TOR, HEX
        .long LIT, 0xFF, ANDD, LIT, 0, LESSNUM, NUM, NUM, NUMGREATER, TYPE
        .long RFROM, BASE_WORD, STORE, EXIT

/* .HEX8 ( u -- ) Print 32-bit value as 8 uppercase hex digits */
    head DOTHEX8, ".HEX8", docolon
        .long BASE_WORD, FETCH, TOR, HEX
        .long LIT, 0, LESSNUM
        .long NUM, NUM, NUM, NUM, NUM, NUM, NUM, NUM
        .long NUMGREATER, TYPE
        .long RFROM, BASE_WORD, STORE, EXIT

/* NAME>STRING ( nt -- c-addr u ) Return name string of NFA */
    head NAMETOSTR, "NAME>STRING", docolon
        .long COUNT, LIT, 0x7F, ANDD, EXIT

/* NAME>INTERPRET ( nt -- xt ) Return execution token of NFA */
    head NAMETOINT, "NAME>INTERPRET", docolon
        .long NFATOCFA, EXIT

/* NAME>COMPILE ( nt -- x xt ) Return compile action for NFA */
    head NAMETOCOMP, "NAME>COMPILE", docolon
        .long DUP, NFATOCFA, SWOP, IMMEDQ, QBRANCH, 1f
        .long LIT, EXECUTE, EXIT
1:      .long LIT, COMMAXT, EXIT

/* TRAVERSE-WORDLIST ( i*x xt wid -- j*x ) Execute xt ( i*x nt -- j*x flag ) for each word */
    head TRAVWL, "TRAVERSE-WORDLIST", docolon
        .long FETCH                     /* xt nfa */
1:      .long DUP, QBRANCH, 2f
        .long TWODUP, TOR, TOR          /* xt nfa  R: nfa xt */
        .long SWOP, EXECUTE             /* ... flag  R: nfa xt */
        .long QBRANCH, 3f
        .long RFROM, RFROM              /* ... xt nfa */
        .long NFATOLFA, FETCH, BRANCH, 1b
3:      .long RFROM, RFROM
2:      .long TWODROP, EXIT

/* XT>NFA ( xt -- nfa | 0 ) Find NFA for execution token across search order */
    head XTTONFA, "XT>NFA", docolon
        .long ORDERN_WORD, FETCH        /* xt cnt */
1:      .long DUP, QBRANCH, 4f
        .long ONEMINUS, DUP, CELLS_WORD, CONTEXT_WORD, PLUS, FETCH, FETCH
        /* stack: xt idx nfa */
2:      .long DUP, QBRANCH, 3f
        .long DUP, NFATOCFA, LIT, 3, CSPICK, EQUAL, QBRANCH, 21f
        /* Found! stack: xt idx nfa -> nfa */
        .long NIP, NIP, EXIT
21:     .long NFATOLFA, FETCH, BRANCH, 2b
3:      .long DROP, BRANCH, 1b
4:      .long TWODROP, LIT, 0, EXIT

/* ===================================================================
 * TOOLS Base Words (.S, DUMP, SEE)  [? and WORDS in forth_m4_high.inc]
 * =================================================================== */

/* .S ( -- ) Non-destructively display data stack depth and contents */
    head DOTS, ".S", docolon
        .long DEPTH_WORD                /* ... d */
        .long LIT, '<', EMIT, DUP, DOT_N, LIT, '>', EMIT, SPACE_WORD
        .long DUP, QBRANCH, 2f
        .long DUP, LIT, 0, XDO
1:      .long DUP, II, MINUS, CSPICK, DOT
        .long XLOOP, 1b
2:      .long DROP, EXIT

/* DUMP ( addr u -- ) Hex + ASCII memory dump (16 bytes per line) */
    head DUMP_WORD, "DUMP", docolon
        .long BASE_WORD, FETCH, TOR, HEX
1:      .long DUP, LIT, 0, GREATER, QBRANCH, 9f
        .long CR_WORD
        .long OVERR, DOTHEX8, LIT, ':', EMIT, SPACE_WORD
        /* row_len = min(u, 16) */
        .long DUP, LIT, 16, MIN_WORD    /* addr u row */
        /* Hex bytes */
        .long DUP, LIT, 0, XDO
2:      .long LIT, 2, CSPICK, II, PLUS, CFETCH, DOTHEX2, SPACE_WORD
        .long XLOOP, 2b
        /* Pad short last line: (16 - row) * 3 spaces */
        .long LIT, 16, OVERR, MINUS, LIT, 3, STAR, SPACES_WORD
        .long LIT, '|', EMIT
        /* ASCII bytes */
        .long DUP, LIT, 0, XDO
3:      .long LIT, 2, CSPICK, II, PLUS, CFETCH
        .long DUP, LIT, 32, LIT, 127, WITHIN, QBRANCH, 31f
        .long EMIT, BRANCH, 32f
31:     .long DROP, LIT, '.', EMIT
32:     .long XLOOP, 3b
        .long LIT, '|', EMIT
        /* Advance: addr u row -> addr+row u-row */
        .long SLASHSTRING, BRANCH, 1b
9:      .long TWODROP, CR_WORD, RFROM, BASE_WORD, STORE, EXIT

/* SEE ( "<spaces>name" -- ) Decompile word definition */
    head SEE_WORD, "SEE", docolon
        .long BL_WORD, WORD, FIND, DUP, ZEROEQUAL
        .long XSQUOTE
        .byte 1
        .ascii "?"
        .balign 4
        .long QABORT                    /* xt immed_flag */
        .long TOR                       /* xt   R: immed */
        .long DUP, XTTONFA, TOR         /* xt   R: immed nfa */
        .long DUP, DECODEBL             /* xt target_even */
        /* Check CODE primitive (target == 0) */
        .long DUP, ZEROEQUAL, QBRANCH, 1f
        .long DROP
        .long XSQUOTE
        .byte 5
        .ascii "CODE "
        .balign 4
        .long TYPE, RFROM, QDUP, QBRANCH, 11f, NAMETOSTR, TYPE
11:     .long XSQUOTE
        .byte 3
        .ascii " @ "
        .balign 4
        .long TYPE, DOTHEX8, CR_WORD, RFROM, DROP, EXIT
1:      /* Check CONSTANT (target == docolon? no, check docon) */
        .long DUP, LIT, docon, LIT, -2, ANDD, EQUAL, QBRANCH, 2f
        .long DROP, TOBODY, FETCH, DOT
        .long XSQUOTE
        .byte 9
        .ascii "CONSTANT "
        .balign 4
        .long TYPE, RFROM, QDUP, QBRANCH, 21f, NAMETOSTR, TYPE
21:     .long CR_WORD, RFROM, DROP, EXIT
2:      /* Check VARIABLE / CREATE (dovar or docreate) */
        .long DUP, LIT, dovar, LIT, -2, ANDD, EQUAL
        .long OVERR, LIT, docreate, LIT, -2, ANDD, EQUAL, ORR_WORD
        .long QBRANCH, 3f
        .long DROP, TOBODY
        .long XSQUOTE
        .byte 9
        .ascii "VARIABLE "
        .balign 4
        .long TYPE, RFROM, QDUP, QBRANCH, 31f, NAMETOSTR, TYPE
31:     .long XSQUOTE
        .byte 3
        .ascii " @ "
        .balign 4
        .long TYPE, DUP, DOTHEX8, SPACE_WORD, LIT, '(', EMIT, SPACE_WORD
        .long FETCH, DOT, LIT, ')', EMIT, CR_WORD, RFROM, DROP, EXIT
3:      /* Check USER */
        .long DUP, LIT, douser, LIT, -2, ANDD, EQUAL, QBRANCH, 4f
        .long DROP, TOBODY, FETCH
        .long XSQUOTE
        .byte 5
        .ascii "USER "
        .balign 4
        .long TYPE, RFROM, QDUP, QBRANCH, 41f, NAMETOSTR, TYPE
41:     .long SPACE_WORD, LIT, '+', EMIT, DOT, CR_WORD, RFROM, DROP, EXIT
4:      /* Check COLON (docolon) */
        .long LIT, docolon, LIT, -2, ANDD, EQUAL, QBRANCH, 5f
        .long LIT, ':', EMIT, SPACE_WORD
        .long RFROM, QDUP, QBRANCH, 42f, NAMETOSTR, TYPE, SPACE_WORD
42:     .long TOBODY                    /* p */
43:     .long DUP, FETCH                /* p cell */
        .long SWOP, CELLPLUS, SWOP      /* p' cell */
        /* EXIT terminates colon decompilation */
        .long DUP, LIT, EXIT, EQUAL, QBRANCH, 44f
        .long TWODROP, LIT, ';', EMIT
        .long RFROM, LIT, 0, GREATER, QBRANCH, 431f
        .long XSQUOTE
        .byte 10
        .ascii " IMMEDIATE"
        .balign 4
        .long TYPE
431:    .long CR_WORD, EXIT
44:     /* LIT -> print next cell as integer */
        .long DUP, LIT, LIT, EQUAL, QBRANCH, 45f
        .long DROP, DUP, FETCH, DOT, CELLPLUS, BRANCH, 43b
45:     /* (S") -> print S" ..." and advance past aligned counted string */
        .long DUP, LIT, XSQUOTE, EQUAL, QBRANCH, 46f
        .long DROP
        .long XSQUOTE
        .byte 3
        .ascii "S\" "
        .balign 4
        .long TYPE
        .long DUP, COUNT, TWODUP, TYPE, LIT, '\"', EMIT, SPACE_WORD
        .long PLUS, ALIGNED_WORD, NIP, BRANCH, 43b
46:     /* Branches & loop words with 1 inline target cell */
        .long DUP, LIT, BRANCH, EQUAL
        .long OVERR, LIT, QBRANCH, EQUAL, ORR_WORD
        .long OVERR, LIT, XLOOP, EQUAL, ORR_WORD
        .long OVERR, LIT, XPLUSLOOP, EQUAL, ORR_WORD
        .long QBRANCH, 47f
        .long XTTONFA, QDUP, QBRANCH, 461f, NAMETOSTR, TYPE
461:    .long LIT, '(', EMIT, DUP, FETCH, DOTHEX8, LIT, ')', EMIT, SPACE_WORD
        .long CELLPLUS, BRANCH, 43b
47:
#if ENABLE_FLOAT
        .long DUP, LIT, XFLIT, EQUAL, QBRANCH, 48f
        .long DROP
        .long XSQUOTE
        .byte 5
        .ascii "FLIT("
        .balign 4
        .long TYPE, DUP, FETCH, DOTHEX8, LIT, ')', EMIT, SPACE_WORD
        .long CELLPLUS, BRANCH, 43b
48:
#endif
#if ENABLE_LOCALS
        .long DUP, LIT, XLOCAL_ALLOC, EQUAL
        .long OVERR, LIT, XLOCAL_FETCH, EQUAL, ORR_WORD
        .long OVERR, LIT, XLOCAL_STORE, EQUAL, ORR_WORD
        .long QBRANCH, 49f
        .long XTTONFA, QDUP, QBRANCH, 481f, NAMETOSTR, TYPE
481:    .long LIT, '(', EMIT, DUP, FETCH, DOT_N, LIT, ')', EMIT, SPACE_WORD
        .long CELLPLUS, BRANCH, 43b
49:
#endif
        /* Normal threaded XT: print name or hex address */
        .long DUP, XTTONFA, QDUP, QBRANCH, 491f
        .long NIP, NAMETOSTR, TYPE, SPACE_WORD, BRANCH, 43b
491:    .long DOTHEX8, SPACE_WORD, BRANCH, 43b
5:      /* Fallback (DOES> or custom action) */
        .long XSQUOTE
        .byte 6
        .ascii "DOES> "
        .balign 4
        .long TYPE, RFROM, QDUP, QBRANCH, 51f, NAMETOSTR, TYPE
51:     .long XSQUOTE
        .byte 3
        .ascii " @ "
        .balign 4
        .long TYPE, TOBODY, DOTHEX8, CR_WORD, RFROM, DROP, EXIT

/* ===================================================================
 * TOOLS-EXT Words (AHEAD, SYNONYM, FORGET, [DEFINED], [UNDEFINED],
 *                  [IF], [ELSE], [THEN])
 * =================================================================== */

/* AHEAD ( C: -- orig ) Compile unconditional forward branch */
    immed AHEAD_WORD, "AHEAD", docolon
        .long LIT, BRANCH, COMMABRANCH
        .long HERE_WORD, DUP, COMMADEST, EXIT

/* SYNONYM ( "<spaces>newname" "<spaces>oldname" -- ) Create word alias */
    head SYNONYM_WORD, "SYNONYM", docolon
        .long CREATE, STORCOLON
        .long BL_WORD, WORD, FIND, DUP, ZEROEQUAL
        .long XSQUOTE
        .byte 1
        .ascii "?"
        .balign 4
        .long QABORT                    /* old_xt flag */
        .long SWOP, COMMAXT, CEXIT
        .long LIT, 0, GREATER, QBRANCH, 1f
        .long IMMEDIATE
1:      .long EXIT

/* FORGET ( "<spaces>name" -- ) Remove RAM word and newer definitions from CURRENT */
    head FORGET_WORD, "FORGET", docolon
        .long BL_WORD, WORD, FIND, ZEROEQUAL
        .long XSQUOTE
        .byte 1
        .ascii "?"
        .balign 4
        .long QABORT                    /* xt */
        .long XTTONFA                   /* nfa */
        .long DUP, LIT, 0x20002000, ULESS
        .long XSQUOTE
        .byte 9
        .ascii "ROM/Flash"
        .balign 4
        .long QABORT
        .long NFATOLFA, DUP, FETCH, CURRENT_WORD, FETCH, STORE
        .long DP_WORD, STORE, EXIT

/* [DEFINED] ( "<spaces>name" -- flag ) True if word exists in search order */
    immed BRACDEFINED, "[DEFINED]", docolon
        .long BL_WORD, WORD, FIND, NIP, ZEROEQUAL, ZEROEQUAL, EXIT

/* [UNDEFINED] ( "<spaces>name" -- flag ) True if word not in search order */
    immed BRACUNDEF, "[UNDEFINED]", docolon
        .long BL_WORD, WORD, FIND, NIP, ZEROEQUAL, EXIT

/* [THEN] ( -- ) No-op delimiter for conditional compilation */
    immed BRACTHEN, "[THEN]", docolon
        .long EXIT

/* [ELSE] ( -- ) Skip tokens until matching [THEN] (or [ELSE] at level 1) */
    immed BRACELSE, "[ELSE]", docolon
        .long LIT, 1                    /* level = 1 */
1:      .long BL_WORD, WORD, COUNT      /* level c-addr u */
        .long DUP, ZEROEQUAL, QBRANCH, 2f
        /* End of line -> try REFILL */
        .long TWODROP, REFILL_WORD, QBRANCH, 9f
        .long BRANCH, 1b
2:      /* Check "[IF]" */
        .long XSQUOTE
        .byte 4
        .ascii "[IF]"
        .balign 4
        .long ENV_EQ, QBRANCH, 3f
        .long TWODROP, ONEPLUS, BRANCH, 1b
3:      /* Check "[ELSE]" */
        .long XSQUOTE
        .byte 6
        .ascii "[ELSE]"
        .balign 4
        .long ENV_EQ, QBRANCH, 4f
        .long TWODROP, DUP, LIT, 1, EQUAL, QBRANCH, 1b
        .long ONEMINUS, BRANCH, 5f
4:      /* Check "[THEN]" */
        .long XSQUOTE
        .byte 6
        .ascii "[THEN]"
        .balign 4
        .long ENV_EQ, QBRANCH, 41f
        .long TWODROP, ONEMINUS, BRANCH, 5f
41:     .long TWODROP, BRANCH, 1b
5:      .long DUP, ZEROEQUAL, QBRANCH, 1b
9:      .long DROP, EXIT

/* [IF] ( flag -- ) Skip to matching [ELSE]/[THEN] if flag == 0 */
    immed BRACIF, "[IF]", docolon
        .long ZEROEQUAL, QBRANCH, 1f
        .long BRACELSE
1:      .long EXIT
