/* forth_core_ext.inc -- Remaining ANS Forth 94 / Forth 2012 CORE-EXT Words (49/49 = 100%)
 *
 * Adds the remaining 26 CORE-EXT words:
 *   0<>, <>, .R, U.R, 2>R, 2R>, 2R@, ROLL, ERASE, UNUSED, HOLDS,
 *   PARSE-NAME, BUFFER:, C", :NONAME, ?DO, VALUE,
 *   DEFER, DEFER@, DEFER!, IS, ACTION-OF, MARKER,
 *   SAVE-INPUT, RESTORE-INPUT, [COMPILE]
 */

/* ===================================================================
 * Fast Thumb-2 Primitives (2>R, 2R>, 2R@, ROLL)
 * =================================================================== */

/* 2>R ( x1 x2 -- ) ( R: -- x1 x2 ) */
    head TWOTOR, "2>R", docode
        ldr   r1, [psp], #4             /* x1 */
        str   r1, [rsp, #-4]!           /* push x1 */
        str   tos, [rsp, #-4]!          /* push x2 */
        ldr   tos, [psp], #4            /* refill TOS */
        next

/* 2R> ( -- x1 x2 ) ( R: x1 x2 -- ) */
    head TWORFROM, "2R>", docode
        str   tos, [psp, #-4]!          /* save TOS */
        ldr   tos, [rsp], #4            /* x2 -> TOS */
        ldr   r1, [rsp], #4             /* x1 */
        str   r1, [psp, #-4]!           /* push x1 */
        next

/* 2R@ ( -- x1 x2 ) ( R: x1 x2 -- x1 x2 ) */
    head TWORFETCH, "2R@", docode
        str   tos, [psp, #-4]!          /* save TOS */
        ldr   r1, [rsp, #4]             /* x1 */
        ldr   tos, [rsp, #0]            /* x2 -> TOS */
        str   r1, [psp, #-4]!           /* push x1 */
        next

/* ROLL ( xu .. x0 u -- x(u-1) .. x0 xu ) */
    head ROLL_WORD, "ROLL", docode
        cmp   tos, #0
        beq   2f
        ldr   r1, [psp, tos, lsl #2]    /* x_u */
        mov   r2, tos                   /* k = u */
1:      subs  r3, r2, #1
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

/* ===================================================================
 * Comparisons, Formatted Output, Memory & String Helpers
 * =================================================================== */

/* 0<> ( x -- flag ) */
    head ZERONEQ, "0<>", docolon
        .long ZEROEQUAL, ZEROEQUAL, EXIT

/* <> ( x1 x2 -- flag ) */
    head NOTEQUAL, "<>", docolon
        .long EQUAL, ZEROEQUAL, EXIT

/* .R ( n1 +n2 -- ) Print signed single right-justified in width +n2 */
    head DOTR, ".R", docolon
        .long TOR, DUP, ABS_WORD, LIT, 0
        .long LESSNUM, NUMS, ROT, SIGN, NUMGREATER
        .long RFROM, OVERR, MINUS, SPACES_WORD
        .long TYPE, EXIT

/* U.R ( u +n -- ) Print unsigned single right-justified in width +n */
    head UDOTR, "U.R", docolon
        .long TOR, LIT, 0
        .long LESSNUM, NUMS, NUMGREATER
        .long RFROM, OVERR, MINUS, SPACES_WORD
        .long TYPE, EXIT

/* ERASE ( addr u -- ) Fill u bytes at addr with 0 */
    head ERASE_WORD, "ERASE", docolon
        .long LIT, 0, FILL, EXIT

/* UNUSED ( -- u ) Remaining free bytes in 64 KB RAM dictionary */
    head UNUSED_WORD, "UNUSED", docolon
        .long LIT, 0x20012000, HERE_WORD, MINUS, EXIT

/* HOLDS ( c-addr u -- ) Prepend string into pictured numeric output buffer */
    head HOLDS_WORD, "HOLDS", docolon
1:      .long DUP, QBRANCH, 2f
        .long ONEMINUS, TWODUP, PLUS, CFETCH, HOLD, BRANCH, 1b
2:      .long TWODROP, EXIT

/* PARSE-NAME ( "<spaces>name<space>" -- c-addr u ) Parse space-delimited name in SOURCE */
    head PARSE_NAME, "PARSE-NAME", docolon
        .long SOURCE, TOIN, FETCH, SLASHSTRING  /* s rem */
        .long BL_WORD, SKIP                     /* start rem1 */
        .long OVERR, SWOP, BL_WORD, SCAN        /* start end rem2 */
        .long DUP, QBRANCH, 1f
        /* Delimiter found: >IN = (end - src_base) + 1 */
        .long DROP, OVERR, MINUS                /* start len */
        .long TWODUP, PLUS, ONEPLUS, SOURCE, DROP, MINUS, TOIN, STORE, EXIT
1:      /* End of input: >IN = src_len */
        .long DROP, OVERR, MINUS
        .long SOURCE, NIP, TOIN, STORE, EXIT

/* ===================================================================
 * Defining Words, Control Flow & Input State
 * =================================================================== */

/* BUFFER: ( u "<spaces>name" -- ) Create uninitialized buffer of u bytes */
    head BUFFER_COLON, "BUFFER:", docolon
        .long CREATE, ALLOT_WORD, EXIT

/* C" ( "ccc<quote>" -- ) Compile counted string literal (relocatable via XSQUOTE) */
    immed CQUOTE, "C\"", docolon
        .long LIT, XSQUOTE, COMMAXT
        .long LIT, '\"', WORD, CFETCH, ONEPLUS
        .long ALLOT_WORD, ALIGN_WORD
        .long LIT, DROP, COMMAXT
        .long LIT, ONEMINUS, COMMAXT, EXIT

/* :NONAME ( -- xt ) Start anonymous colon definition */
    head COLON_NONAME, ":NONAME", docolon
        .long ALIGN_WORD, HERE_WORD, ONEPLUS    /* Thumb XT */
        .long LIT, docolon, COMMACF
        .long RIGHTBRACKET, EXIT

/* ?DO ( C: -- do-sys ) Skip loop if limit == start */
    immed QDO_WORD, "?DO", docolon
        .long LIT, 0, TOL                       /* leave-stack sentinel */
        .long LIT, TWODUP, COMMAXT
        .long LIT, EQUAL, COMMAXT
        .long LIT, QBRANCH, COMMABRANCH
        .long HERE_WORD, DUP, COMMADEST         /* skip_dest */
        .long LIT, TWODROP, COMMAXT
        .long LIT, BRANCH, COMMABRANCH
        .long HERE_WORD, DUP, COMMADEST, TOL    /* leave_dest on leave stack */
        .long THEN                              /* resolve skip_dest here */
        .long LIT, XDO, COMMAXT
        .long HERE_WORD, EXIT                   /* loop back-target */

/* VALUE ( x "<spaces>name" -- ) Define modifiable single-cell value */
    head VALUE_WORD, "VALUE", docolon
        .long ALIGN_WORD, HERE_WORD, TOR
        .long COMMA_WORD                        /* store initial x */
        .long CREATE, STORCOLON
        .long LIT, LIT, COMMAXT, RFROM, COMMA_WORD
        .long LIT, FETCH, COMMAXT, CEXIT, EXIT

/* DEFER ( "<spaces>name" -- ) Define deferred execution word */
    head DEFER_WORD, "DEFER", docolon
        .long ALIGN_WORD, HERE_WORD, TOR
        .long LIT, ABORT_WORD, COMMA_WORD       /* default target = ABORT */
        .long CREATE, STORCOLON
        .long LIT, LIT, COMMAXT, RFROM, COMMA_WORD
        .long LIT, FETCH, COMMAXT
        .long LIT, EXECUTE, COMMAXT, CEXIT, EXIT

/* DEFER@ ( xt1 -- xt2 ) Fetch current target XT of deferred word */
    head DEFER_FETCH, "DEFER@", docolon
        .long TOBODY, CELLPLUS, FETCH, FETCH, EXIT

/* DEFER! ( xt2 xt1 -- ) Set target XT of deferred word */
    head DEFER_STORE, "DEFER!", docolon
        .long TOBODY, CELLPLUS, FETCH, STORE, EXIT

/* IS ( xt "<spaces>name" -- ) Set deferred word in interpret or compile mode */
    immed IS_WORD, "IS", docolon
        .long TICK
        .long STATE_WORD, FETCH, QBRANCH, 1f
        .long LIT, LIT, COMMAXT, COMMA_WORD
        .long LIT, DEFER_STORE, COMMAXT, EXIT
1:      .long DEFER_STORE, EXIT

/* ACTION-OF ( "<spaces>name" -- xt ) Fetch deferred word's XT in interpret or compile mode */
    immed ACTION_OF, "ACTION-OF", docolon
        .long TICK
        .long STATE_WORD, FETCH, QBRANCH, 1f
        .long LIT, LIT, COMMAXT, COMMA_WORD
        .long LIT, DEFER_FETCH, COMMAXT, EXIT
1:      .long DEFER_FETCH, EXIT

/* MARKER ( "<spaces>name" -- ) Save dictionary state; executing name restores it */
    head MARKER_WORD, "MARKER", docolon
        .long ALIGN_WORD
        .long CURRENT_WORD, FETCH               /* wid */
        .long DUP, FETCH                        /* wid old_head */
        .long HERE_WORD                         /* wid old_head old_dp */
        .long CREATE, STORCOLON
        /* Compile: LIT old_dp  DP  !  LIT old_head  LIT wid  !  EXIT */
        .long LIT, LIT, COMMAXT, COMMA_WORD     /* old_dp */
        .long LIT, DP_WORD, COMMAXT
        .long LIT, STORE, COMMAXT
        .long LIT, LIT, COMMAXT, COMMA_WORD     /* old_head */
        .long LIT, LIT, COMMAXT, COMMA_WORD     /* wid */
        .long LIT, STORE, COMMAXT
        .long CEXIT, EXIT

/* SAVE-INPUT ( -- src_addr src_len >in blk srcid 5 ) */
    head SAVE_INPUT, "SAVE-INPUT", docolon
        .long TICKSOURCE, TWOFETCH
        .long TOIN, FETCH
#if ENABLE_BLOCK
        .long BLK_WORD, FETCH
#else
        .long LIT, 0
#endif
        .long SRCID_WORD, FETCH
        .long LIT, 5, EXIT

/* RESTORE-INPUT ( src_addr src_len >in blk srcid 5 -- flag ) Returns 0 on success */
    head RESTORE_INPUT, "RESTORE-INPUT", docolon
        .long LIT, 5, EQUAL, QBRANCH, 9f
        .long SRCID_WORD, STORE
#if ENABLE_BLOCK
        .long BLK_WORD, STORE
#else
        .long DROP
#endif
        .long TOIN, STORE
        .long TICKSOURCE, TWOSTORE
        .long FALSE_WORD, EXIT
9:      .long TRUE_WORD, EXIT

/* [COMPILE] ( "<spaces>name" -- ) Compile next word unconditionally */
    immed BRAC_COMPILE, "[COMPILE]", docolon
        .long TICK, COMMAXT, EXIT

/* ===================================================================
 * SwiftForth-Style RAM Dictionary Checkpointing (GILD / EMPTY)
 * =================================================================== */

    .section .bss.gild_state, "aw", %nobits
    .balign 4
gild_dp:
    .space 4
gild_latest:
    .space 4
    .text

/* (GILD-DP) ( -- a-addr ) Address of gilded DP checkpoint */
    head GILD_DP_ADDR, "(GILD-DP)", docode
        str   tos, [psp, #-4]!
        ldr   tos, =gild_dp
        next

/* (GILD-LATEST) ( -- a-addr ) Address of gilded FORTH-WORDLIST head */
    head GILD_LAT_ADDR, "(GILD-LATEST)", docode
        str   tos, [psp, #-4]!
        ldr   tos, =gild_latest
        next

    .ltorg

/* GILD ( -- ) Protect all current RAM definitions from future EMPTY rollbacks */
    head GILD_WORD, "GILD", docolon
        .long HERE_WORD, GILD_DP_ADDR, STORE
        .long FORTH_WL, FETCH, GILD_LAT_ADDR, STORE
        .long EXIT

/* EMPTY ( -- ) Roll back RAM dictionary to last GILD checkpoint (or boot/Flash state) */
    head EMPTY_WORD, "EMPTY", docolon
        .long GILD_DP_ADDR, FETCH, QDUP, QBRANCH, 1f
        .long DP_WORD, STORE
        .long GILD_LAT_ADDR, FETCH, FORTH_WL, STORE
        .long ONLY_WORD, FORTH_WORD, DEFINITIONS_WORD, EXIT
1:      /* No GILD called yet -> roll back to clean post-boot / post-FLASH-SAVE RAM base */
        .long LIT, 0x20002000, DP_WORD, STORE
        /* Walk FORTH-WORDLIST down until NFA < 0x20002000 (ROM or Flash) */
        .long FORTH_WL, FETCH
2:      .long DUP, LIT, 0x20002000, ULESS, ZEROEQUAL, QBRANCH, 3f
        .long NFATOLFA, FETCH, BRANCH, 2b
3:      .long FORTH_WL, STORE
        .long ONLY_WORD, FORTH_WORD, DEFINITIONS_WORD, EXIT
