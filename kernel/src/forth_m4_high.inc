/*  Forth Kernel, 32-bit, for ARM Cortex M4
 *  ..based on CamelForth for the Z80382  ("Z382")
 *  portions (C) 2003 Douglas Beattie Jr.
 * 
 *  (C) 1994 Bradford J. Rodriguez
 *  Permission is granted to freely copy, modify,
 *  and distribute this program for personal or
 *  educational use. Commercial inquiries should
 *  be directed to the author at 115 First St.,
 *  # 105, Collingwood, Ontario L9Y 4W3, Canada
 */
 
/* forth_m4_high.S -- High-Level Forth Kernel Words for ARM Cortex-M4
 * Ported from CAML382h.S (CamelForth 32-bit by Douglas Beattie Jr. / Brad Rodriguez)
 */

/* SYSTEM VARIABLES & CONSTANTS ===================================== */

/* BL ( -- char ) */
    head BL_WORD, "BL", docon
        .long 0x20

/* TRUE ( -- flag ) */
    head TRUE_WORD, "TRUE", docon
        .long -1

/* FALSE ( -- flag ) */
    head FALSE_WORD, "FALSE", docon
        .long 0

/* TIBSIZE ( -- n ) */
    head TIBSIZE_WORD, "TIBSIZE", docon
        .long 256

/* TIB ( -- a-addr ) */
    head TIB_WORD, "TIB", docon
        .long 0x20001100

/* U0 ( -- a-addr ) User area base address */
    head U0_WORD, "U0", douser
        .long 0 * 4

/* >IN ( -- a-addr ) Offset into TIB */
    head TOIN, ">IN", douser
        .long 1 * 4

/* BASE ( -- a-addr ) Number conversion radix */
    head BASE_WORD, "BASE", douser
        .long 2 * 4

/* STATE ( -- a-addr ) Compiler state */
    head STATE_WORD, "STATE", douser
        .long 3 * 4

/* DP ( -- a-addr ) Dictionary pointer */
    head DP_WORD, "DP", douser
        .long 4 * 4

/* 'SOURCE ( -- a-addr ) Two cells: len, adrs */
    head TICKSOURCE, "'SOURCE", douser
        .long 5 * 4

/* LATEST ( -- a-addr ) Last word in dictionary */
    head LATEST_WORD, "LATEST", douser
        .long 7 * 4

/* HP ( -- a-addr ) HOLD pointer */
    head HP_WORD, "HP", douser
        .long 8 * 4

/* LP ( -- a-addr ) Leave-stack pointer */
    head LP_WORD, "LP", douser
        .long 9 * 4

/* CURRENT ( -- a-addr ) Compilation wordlist wid */
    head CURRENT_WORD, "CURRENT", douser
        .long 11 * 4

/* ORDER# ( -- a-addr ) Number of wordlists in search order */
    head ORDERN_WORD, "ORDER#", douser
        .long 12 * 4

/* LASTNFA ( -- a-addr ) NFA of most recently created definition */
    head LASTNFA_WORD, "LASTNFA", douser
        .long 13 * 4

#if ENABLE_LOCALS
/* LOCSP ( -- a-addr ) Runtime locals stack pointer */
    head LOCSP_WORD, "LOCSP", douser
        .long 14 * 4

/* LOCAL# ( -- a-addr ) Compile-time active local count */
    head LOCALN_WORD, "LOCAL#", douser
        .long 15 * 4
#endif

/* CONTEXT ( -- a-addr ) Base of 16-cell search-order stack */
    head CONTEXT_WORD, "CONTEXT", douser
        .long 16 * 4

/* HANDLER ( -- a-addr ) Active CATCH exception frame on RSP (0 = none) */
    head HANDLER_WORD, "HANDLER", douser
        .long 32 * 4

#if ENABLE_BLOCK
/* BLK ( -- a-addr ) Current block number being interpreted (0 = console/EVALUATE) */
    head BLK_WORD, "BLK", douser
        .long 33 * 4

/* SCR ( -- a-addr ) Most recently LISTed block number */
    head SCR_WORD, "SCR", douser
        .long 34 * 4

/* CURBUF ( -- a-addr ) Pointer to most recently referenced block cache descriptor */
    head CURBUF_WORD, "CURBUF", douser
        .long 35 * 4

/* BLKAGE ( -- a-addr ) Monotonic LRU counter for block cache */
    head BLKAGE_WORD, "BLKAGE", douser
        .long 36 * 4

/* BLOCK-OFFSET ( -- a-addr ) Starting 512-byte SD LBA for Forth block 0 */
    head BLKOFF_WORD, "BLOCK-OFFSET", douser
        .long 37 * 4

/* 'BLK-READ ( -- a-addr ) Vectored block read XT ( addr blk -- ior ) */
    head BLK_RD_XT, "'BLK-READ", douser
        .long 38 * 4

/* 'BLK-WRITE ( -- a-addr ) Vectored block write XT ( addr blk -- ior ) */
    head BLK_WR_XT, "'BLK-WRITE", douser
        .long 39 * 4
#endif

#if ENABLE_EDITOR
/* ED-ROW ( -- a-addr ) Block editor cursor row (0..15) */
    head ED_ROW, "ED-ROW", douser
        .long 40 * 4

/* ED-COL ( -- a-addr ) Block editor cursor col (0..63) */
    head ED_COL, "ED-COL", douser
        .long 41 * 4
#endif

#if ENABLE_FLOAT
/* FSP ( -- a-addr ) Floating-point stack pointer (top 0x20000800) */
    head FSP_WORD, "FSP", douser
        .long 42 * 4

/* FPREC ( -- a-addr ) Floating-point significant digits (default 7) */
    head FPREC_WORD, "FPREC", douser
        .long 43 * 4
#endif

/* SRCID ( -- a-addr ) Current input source ID (0=console, -1=EVALUATE, >0=fileid) */
    head SRCID_WORD, "SRCID", douser
        .long 44 * 4

/* SOURCE-ID ( -- 0 | -1 | fileid ) Return current input source identifier */
    head SOURCE_ID, "SOURCE-ID", docolon
        .long SRCID_WORD, FETCH, EXIT

/* S0 ( -- a-addr ) Parameter stack top */
    head S0_WORD, "S0", docon
        .long 0x20001800

/* PAD ( -- a-addr ) PAD buffer */
    head PAD_WORD, "PAD", docon
        .long 0x20001200

/* L0 ( -- a-addr ) Leave stack bottom */
    head L0_WORD, "L0", docon
        .long 0x20001600

/* R0 ( -- a-addr ) Return stack top */
    head R0_WORD, "R0", docon
        .long 0x20002000

/* UINIT ( -- addr ) Initial values for user area */
    head UINIT_WORD, "UINIT", docon
        .long uinit_data

/* #INIT ( -- n ) # bytes of user area init data */
    head NINIT, "#INIT", docon
        .long 16 * 4

/* ARITHMETIC OPERATORS ============================================= */

/* S>D ( n -- d ) Single to double precision */
    head STOD, "S>D", docolon
        .long DUP, ZEROLESS, EXIT

/* ?NEGATE ( n1 n2 -- n3 ) Negate n1 if n2 is negative */
    head QNEGATE, "?NEGATE", docolon
        .long ZEROLESS, QBRANCH, 1f, NEGATE
1:      .long EXIT

/* ABS ( n1 -- +n2 ) Absolute value */
    head ABS_WORD, "ABS", docolon
        .long DUP, QNEGATE, EXIT

/* DNEGATE ( d1 -- d2 ) Negate double precision */
    head DNEGATE, "DNEGATE", docolon
        .long SWOP, INVERT, SWOP, INVERT, LIT, 1, MPLUS, EXIT

/* ?DNEGATE ( d1 n -- d2 ) Negate d1 if n negative */
    head QDNEGATE, "?DNEGATE", docolon
        .long ZEROLESS, QBRANCH, 1f, DNEGATE
1:      .long EXIT

/* D+ ( d1 d2 -- d3 ) Double addition */
    head DPLUS, "D+", docode
        /* d2 = [psp], tos ; d1 = [psp,#8], [psp,#4] */
        ldr r2, [psp]          /* d2_lo */
        ldr r3, [psp, #4]      /* d1_hi */
        ldr r8, [psp, #8]      /* d1_lo */
        adds r8, r8, r2        /* lo result */
        adcs tos, r3, tos      /* hi result */
        str r8, [psp, #8]
        adds psp, psp, #8
        next

/* D- ( d1 d2 -- d3 ) Double subtraction */
    head DMINUS, "D-", docolon
        .long DNEGATE, DPLUS, EXIT

/* M+ ( d n -- d' ) Double + single */
    head MPLUS, "M+", docolon
        .long STOD, DPLUS, EXIT

/* MIN ( n1 n2 -- n3 ) */
    head MIN_WORD, "MIN", docolon
        .long TWODUP, GREATER, QBRANCH, 1f, SWOP
1:      .long DROP, EXIT

/* MAX ( n1 n2 -- n3 ) */
    head MAX_WORD, "MAX", docolon
        .long TWODUP, LESS, QBRANCH, 1f, SWOP
1:      .long DROP, EXIT

/* D< ( d1 d2 -- flag ) Double signed comparison */
    head DLESS, "D<", docode
        ldr r2, [psp]          /* d2_lo */
        ldr r3, [psp, #4]      /* d1_hi */
        ldr r8, [psp, #8]      /* d1_lo */
        cmp r3, tos            /* compare high words */
        bne 1f
        cmp r8, r2            /* compare low words unsigned */
        blo 2f
        b 3f
1:      blt 2f
3:      movs tos, #0           /* false */
        b 4f
2:      movs tos, #-1          /* true */
4:      adds psp, psp, #12
        next

/* M* / ( d1 n1 +n2 -- d2 ) 96-bit intermediate signed scaling */
    head MSTARSLASH, "M*/", docode
        ldr   r1, [psp], #4     /* r1 = n1 (signed) */
        ldr   r2, [psp], #4     /* r2 = d1_hi (signed) */
        ldr   r3, [psp]         /* r3 = d1_lo (keep slot for d2_lo) */
        eor   r12, r1, r2       /* bit 31 = sign of result */
        cmp   r1, #0
        it    lt
        rsblt r1, r1, #0        /* r1 = |n1| */
        cmp   r2, #0
        bge   1f
        movs  r8, #0
        rsbs  r3, r3, #0
        sbc   r2, r8, r2        /* (r2:r3) = |d1| */
1:      umull r8, r9, r3, r1    /* (r9:r8) = |d1_lo| * |n1| */
        movs  r10, #0
        umlal r9, r10, r2, r1   /* (r10:r9:r8) = 96-bit |d1| * |n1| */
        movs  r11, #64          /* 64 quotient bits */
2:      adds  r8, r8, r8
        adcs  r9, r9, r9
        adcs  r10, r10, r10
        bcs   3f
        cmp   r10, tos
        blo   4f
3:      subs  r10, r10, tos
        orr   r8, r8, #1
4:      subs  r11, r11, #1
        bne   2b
        cmp   r12, #0
        bge   5f
        movs  r11, #0
        rsbs  r8, r8, #0
        sbc   r9, r11, r9       /* negate 64-bit quotient */
5:      str   r8, [psp]         /* d2_lo */
        mov   tos, r9           /* d2_hi */
        next

/* /MOD ( n1 n2 -- rem quot ) */
    head SLASHMOD, "/MOD", docolon
        .long TOR, STOD, RFROM, SMSLASHREM, EXIT

/* / ( n1 n2 -- quot ) */
    head SLASH, "/", docolon
        .long SLASHMOD, NIP, EXIT

/* MOD ( n1 n2 -- rem ) */
    head MOD_WORD, "MOD", docolon
        .long SLASHMOD, DROP, EXIT

@ */MOD ( n1 n2 n3 -- rem quot )
    head STARSLASHMOD, "*/MOD", docolon
        .long TOR, MSTAR, RFROM, SMSLASHREM, EXIT

@ */ ( n1 n2 n3 -- quot )
    head STARSLASH, "*/", docolon
        .long STARSLASHMOD, NIP, EXIT

/* NIP ( x1 x2 -- x2 ) */
    head NIP, "NIP", docode
        adds psp, psp, #4
        next

/* TUCK ( x1 x2 -- x2 x1 x2 ) */
    head TUCK, "TUCK", docolon
        .long SWOP, OVERR, EXIT

/* PICK ( xu .. x0 u -- xu .. x0 xu ) Copy u-th stack item */
    head PICK_WORD, "PICK", docode
        ldr   tos, [psp, tos, lsl #2]
        next

/* NUMERIC OUTPUT =================================================== */

/* HEX ( -- ) Set BASE to 16 */
    head HEX, "HEX", docolon
        .long LIT, 16, BASE_WORD, STORE, EXIT

/* DECIMAL ( -- ) Set BASE to 10 */
    head DECIMAL, "DECIMAL", docolon
        .long LIT, 10, BASE_WORD, STORE, EXIT

/* COUNT ( c-addr1 -- c-addr2 u ) */
    head COUNT, "COUNT", docolon
        .long DUP, CHARPLUS, SWOP, CFETCH, EXIT

/* HERE ( -- a-addr ) */
    head HERE_WORD, "HERE", docolon
        .long DP_WORD, FETCH, EXIT

/* ALLOT ( n -- ) */
    head ALLOT_WORD, "ALLOT", docolon
        .long DP_WORD, PLUSSTORE, EXIT

/* , ( x -- ) Append cell to dictionary */
    head COMMA_WORD, ",", docolon
        .long HERE_WORD, STORE, LIT, 4, ALLOT_WORD, EXIT

/* C, ( char -- ) Append char to dictionary */
    head CCOMMA, "C,", docolon
        .long HERE_WORD, CSTORE, LIT, 1, ALLOT_WORD, EXIT

/* UD/MOD ( ud1 u2 -- u3 ud4 ) 64/32 -> 32-bit rem, 64-bit quot */
    head UDSLASHMOD, "UD/MOD", docolon
        .long TOR, LIT, 0, RFETCH, UMSLASHMOD, ROT, ROT
        .long RFROM, UMSLASHMOD, ROT, EXIT

/* HOLD ( char -- ) Insert character into numeric buffer */
    head HOLD, "HOLD", docode
        ldr t1, [up, #32]       /* t1 = HP pointer (PAD) */
        subs t1, t1, #1
        str t1, [up, #32]       /* update HP */
        strb tos, [t1]          /* store char byte at HP */
        ldr tos, [psp], #4      /* pop char */
        next

/* <# ( -- ) Initialize formatted numeric output */
    head LESSNUM, "<#", docode
        mov32 t1, 0x20001200    /* PAD buffer */
        str t1, [up, #32]       /* HP = PAD */
        next

/* SIGN ( n -- ) Append minus sign if n is negative */
    head SIGN, "SIGN", docolon
        .long ZEROLESS, QBRANCH, 1f, LIT, '-', HOLD
1:      .long EXIT

/* >digit ( n -- char ) Convert 0..35 to ASCII digit */
    head TODIGIT, ">digit", docolon
        .long DUP, LIT, 9, GREATER, LIT, 7, ANDD, PLUS
        .long LIT, '0', PLUS, EXIT

/* # ( ud1 -- ud2 ) Extract one digit */
    head NUM, "#", docolon
        .long BASE_WORD, FETCH, UDSLASHMOD, ROT, TODIGIT, HOLD, EXIT

/* #S ( ud1 -- ud2 ) Extract all digits */
    head NUMS, "#S", docolon
1:      .long NUM, TWODUP, ORR_WORD, ZEROEQUAL, QBRANCH, 1b, EXIT

/* #> ( ud1 -- c-addr u ) Complete numeric formatting */
    head NUMGREATER, "#>", docode
        ldr t1, [up, #32]       /* c-addr = HP */
        mov32 t2, 0x20001200    /* PAD */
        subs t2, t2, t1         /* u = PAD - HP */
        str t1, [psp]           /* c-addr replaces d_lo */
        mov tos, t2             /* u in tos */
        next

/* U. ( u -- ) Print unsigned number */
    head UDOT, "U.", docolon
        .long LESSNUM, LIT, 0, NUMS, NUMGREATER, TYPE, SPACE_WORD, EXIT

/* . ( n -- ) Print signed number */
    head DOT, ".", docolon
        .long LESSNUM, DUP, ABS_WORD, LIT, 0, NUMS
        .long ROT, SIGN, NUMGREATER, TYPE, SPACE_WORD, EXIT

/* ? ( a-addr -- ) Display contents of address */
    head QUESTION, "?", docolon
        .long FETCH, DOT, EXIT

/* TERMINAL I/O & STRINGS =========================================== */

/* SPACE ( -- ) Emit a space */
    head SPACE_WORD, "SPACE", docolon
        .long BL_WORD, EMIT, EXIT

/* SPACES ( n -- ) Emit n spaces */
    head SPACES_WORD, "SPACES", docolon
        .long LIT, 0, MAX_WORD, QDUP, QBRANCH, 3f
1:      .long SPACE_WORD, ONEMINUS, DUP, QBRANCH, 2f, BRANCH, 1b
2:      .long DROP
3:      .long EXIT

/* TYPE ( c-addr u -- ) Output string */
    head TYPE, "TYPE", docode
        ldr t1, [psp], #4      /* c-addr */
        cmp tos, #0
        beq 2f
        mov t2, tos            /* t2 = count */
1:      ldrb r0, [t1], #1
        push {r1-r3, lr}
        bl forth_tx_char
        pop {r1-r3, lr}
        subs t2, t2, #1
        bne 1b
2:      ldr tos, [psp], #4
        next

/* CR ( -- ) Output carriage return and newline */
    head CR_WORD, "CR", docolon
        .long LIT, 13, EMIT, LIT, 10, EMIT, EXIT

/* SOURCE ( -- c-addr u ) */
    head SOURCE, "SOURCE", docolon
        .long TICKSOURCE, TWOFETCH, EXIT

/* /STRING ( c-addr1 u1 n -- c-addr2 u2 ) Trim string */
    head SLASHSTRING, "/STRING", docolon
        .long ROT, OVERR, PLUS, ROT, ROT, MINUS, EXIT

/* >COUNTED ( src n dst -- ) Copy to counted string */
    head TOCOUNTED, ">COUNTED", docolon
        .long TWODUP, CSTORE, CHARPLUS, SWOP, CMOVE, EXIT

/* PARSE ( char "ccc<char>" -- c-addr u ) Parse delimited string without skipping leading delims */
    head PARSE_WORD, "PARSE", docolon
        .long TOR, SOURCE, TOIN, FETCH, SLASHSTRING
        .long OVERR, SWOP, RFROM, SCAN
        .long DUP, QBRANCH, 1f
        .long DROP, OVERR, MINUS
        .long DUP, ONEPLUS, TOIN, PLUSSTORE, EXIT
1:      .long DROP, OVERR, MINUS
        .long DUP, TOIN, PLUSSTORE, EXIT

/* WORD ( char -- c-addr ) Parse next word delimited by char */
    head WORD, "WORD", docolon
        .long DUP, SOURCE, TOIN, FETCH, SLASHSTRING
        .long DUP, TOR, ROT, SKIP
        .long OVERR, TOR, ROT, SCAN
        .long DUP, QBRANCH, 1f, ONEMINUS
1:      .long RFROM, RFROM, ROT, MINUS, TOIN, PLUSSTORE
        .long TUCK, MINUS
        .long HERE_WORD, TOCOUNTED, HERE_WORD
        .long BL_WORD, OVERR, COUNT, PLUS, CSTORE, EXIT

/* (S") ( -- c-addr u ) Runtime for S" string literal */
    head XSQUOTE, "(S\")", docode
        str tos, [psp, #-4]!
        ldrb t1, [f_ip], #1      /* t1 = length */
        str f_ip, [psp, #-4]!    /* c-addr */
        mov tos, t1              /* u */
        adds f_ip, f_ip, t1
        adds f_ip, f_ip, #3
        bics f_ip, f_ip, #3      /* align IP to 4 bytes */
        next

/* S" ( -- ) Compile inline string */
    immed SQUOTE, "S\"", docolon
        .long LIT, XSQUOTE, COMMAXT
        .long LIT, '\"', WORD, CFETCH, ONEPLUS
        .long ALIGNED_WORD, ALLOT_WORD, EXIT

/* ." ( -- ) Compile string to print at runtime */
    immed DOTQUOTE, ".\"", docolon
        .long SQUOTE
        .long LIT, TYPE, COMMAXT, EXIT

/* DICTIONARY LOOKUP & COMPILER ===================================== */

/* NFA>LFA ( nfa -- lfa ) */
    head NFATOLFA, "NFA>LFA", docolon
        .long LIT, 5, MINUS, EXIT

/* NFA>CFA ( nfa -- cfa )
 * Result is aligned to 4 bytes and has Thumb mode bit set (+1)
 */
    head NFATOCFA, "NFA>CFA", docolon
        .long COUNT, LIT, 0x7F, ANDD, PLUS, ALIGNED_WORD, ONEPLUS, EXIT

/* IMMED? ( nfa -- flag ) */
    head IMMEDQ, "IMMED?", docolon
        .long ONEMINUS, CFETCH, EXIT

/* SEARCH-WORDLIST ( c-addr u wid -- 0 | xt 1 | xt -1 )
 * Search a single wordlist for (c-addr u)
 */
    head SEARCH_WL, "SEARCH-WORDLIST", docolon
        .long FETCH
1:      /* stack: c-addr u nfa */
        .long DUP, QBRANCH, 4f
        .long DUP, CFETCH
        .long ROT, DUP, TOR
        .long EQUAL, QBRANCH, 5f
        .long TWODUP, CHARPLUS, RFETCH, SEQUAL
        .long ZEROEQUAL, QBRANCH, 5f
        /* Match found: stack is c-addr nfa, R: u */
        .long RFROM, DROP, NIP
        .long DUP, NFATOCFA, SWOP, IMMEDQ
        .long QBRANCH, 3f
        .long LIT, 1, EXIT
3:      .long LIT, -1, EXIT
5:      /* Mismatch: stack is c-addr nfa, R: u */
        .long RFROM, SWOP
        .long NFATOLFA, FETCH, BRANCH, 1b
4:      /* Not found: stack is c-addr u 0 */
        .long NIP, NIP, EXIT

/* FIND ( c-addr -- c-addr 0 | xt 1 | xt -1 )
 * Searches wordlists in CONTEXT from top (ORDER#-1) down to 0
 */
    head FIND, "FIND", docolon
        .long ORDERN_WORD, FETCH
1:      /* stack: c-addr i */
        .long DUP, QBRANCH, 4f
        .long ONEMINUS
        .long TWODUP, CELLS_WORD, CONTEXT_WORD, PLUS, FETCH
        .long SWOP, COUNT, ROT, SEARCH_WL
        .long QDUP, QBRANCH, 1b
        /* Found: stack is c-addr i xt flag */
        .long TOR, TOR, TWODROP, RFROM, RFROM, EXIT
4:      /* Not found: stack is c-addr 0 */
        .long EXIT

/* SEARCH-ORDER WORD SET (ANS 94 / Forth 2012) ====================== */

/* FORTH-WORDLIST ( -- wid ) Return wid of the standard Forth wordlist */
    head FORTH_WL, "FORTH-WORDLIST", docolon
        .long LATEST_WORD, EXIT

/* WORDLIST ( -- wid ) Create a new empty wordlist */
    head WORDLIST_WORD, "WORDLIST", docolon
        .long ALIGN_WORD, HERE_WORD, LIT, 0, COMMA_WORD, EXIT

/* GET-CURRENT ( -- wid ) Return compilation wordlist */
    head GET_CURRENT, "GET-CURRENT", docolon
        .long CURRENT_WORD, FETCH, EXIT

/* SET-CURRENT ( wid -- ) Set compilation wordlist */
    head SET_CURRENT, "SET-CURRENT", docolon
        .long CURRENT_WORD, STORE, EXIT

/* DEFINITIONS ( -- ) Make top of search order the compilation wordlist */
    head DEFINITIONS_WORD, "DEFINITIONS", docolon
        .long ORDERN_WORD, FETCH, DUP, QBRANCH, 1f
        .long ONEMINUS, CELLS_WORD, CONTEXT_WORD, PLUS, FETCH
        .long SET_CURRENT, EXIT
1:      .long DROP, EXIT

/* GET-ORDER ( -- widn ... wid1 n ) Push search order bottom-to-top + count */
    head GET_ORDER, "GET-ORDER", docolon
        .long ORDERN_WORD, FETCH, DUP, QBRANCH, 2f
        .long LIT, 0, XDO
1:      .long CONTEXT_WORD, II, CELLS_WORD, PLUS, FETCH
        .long XLOOP, 1b
        .long ORDERN_WORD, FETCH
2:      .long EXIT

/* SET-ORDER ( widn ... wid1 n -- ) Replace search order (-1 = default) */
    head SET_ORDER, "SET-ORDER", docolon
        .long DUP, LIT, -1, EQUAL, QBRANCH, 1f
        .long DROP, FORTH_WL, CONTEXT_WORD, STORE
        .long LIT, 1, ORDERN_WORD, STORE, EXIT
1:      .long DUP, LIT, 0, LIT, 17, WITHIN, ZEROEQUAL
        .long XSQUOTE
        .byte 6
        .ascii "ORDER?"
        .balign 4
        .long QABORT
        .long DUP, ORDERN_WORD, STORE
2:      .long DUP, QBRANCH, 3f
        .long ONEMINUS
        .long SWOP, OVERR, CELLS_WORD, CONTEXT_WORD, PLUS, STORE
        .long BRANCH, 2b
3:      .long DROP, EXIT

/* (SET-TOP) ( wid -- ) Replace top of search order with wid */
    head SET_TOP_WL, "(SET-TOP)", docolon
        .long ORDERN_WORD, FETCH, DUP, QBRANCH, 1f
        .long ONEMINUS, CELLS_WORD, CONTEXT_WORD, PLUS, STORE, EXIT
1:      .long DROP, LIT, 1, SET_ORDER, EXIT

/* ONLY ( -- ) Set minimum default search order */
    head ONLY_WORD, "ONLY", docolon
        .long LIT, -1, SET_ORDER, EXIT

/* FORTH ( -- ) Replace top of search order with FORTH-WORDLIST */
    head FORTH_WORD, "FORTH", docolon
        .long FORTH_WL, SET_TOP_WL, EXIT

/* ALSO ( -- ) Duplicate top of search order */
    head ALSO_WORD, "ALSO", docolon
        .long ORDERN_WORD, FETCH, DUP, ZEROEQUAL, QBRANCH, 1f
        .long DROP, FORTH_WL, LIT, 1, SET_ORDER, EXIT
1:      .long DUP, LIT, 16, LESS, ZEROEQUAL
        .long XSQUOTE
        .byte 6
        .ascii "ORDER?"
        .balign 4
        .long QABORT
        .long DUP, ONEMINUS, CELLS_WORD, CONTEXT_WORD, PLUS, FETCH
        .long OVERR, CELLS_WORD, CONTEXT_WORD, PLUS, STORE
        .long ONEPLUS, ORDERN_WORD, STORE, EXIT

/* PREVIOUS ( -- ) Drop top wordlist from search order */
    head PREVIOUS_WORD, "PREVIOUS", docolon
        .long ORDERN_WORD, FETCH, DUP, ZEROGREATER, QBRANCH, 1f
        .long ONEMINUS, ORDERN_WORD, STORE, EXIT
1:      .long DROP, EXIT

/* .WID ( wid -- ) Print FORTH or hex wid address */
    head DOT_WID, ".WID", docolon
        .long DUP, FORTH_WL, EQUAL, QBRANCH, 1f
        .long DROP, XSQUOTE
        .byte 6
        .ascii "FORTH "
        .balign 4
        .long TYPE, EXIT
1:      .long BASE_WORD, FETCH, TOR, HEX, UDOT, RFROM, BASE_WORD, STORE, EXIT

/* ORDER ( -- ) Display search order and compilation wordlist */
    head ORDER_WORD, "ORDER", docolon
        .long XSQUOTE
        .byte 8
        .ascii "Search: "
        .balign 4
        .long TYPE
        .long ORDERN_WORD, FETCH
1:      .long DUP, QBRANCH, 2f
        .long ONEMINUS
        .long DUP, CELLS_WORD, CONTEXT_WORD, PLUS, FETCH, DOT_WID
        .long BRANCH, 1b
2:      .long DROP, CR_WORD
        .long XSQUOTE
        .byte 9
        .ascii "Current: "
        .balign 4
        .long TYPE
        .long GET_CURRENT, DOT_WID, CR_WORD, EXIT

/* VOCABULARY ( "<spaces>name" -- ) Define a named wordlist */
    head VOCABULARY_WORD, "VOCABULARY", docolon
        .long WORDLIST_WORD
        .long CREATE, STORCOLON
        .long LIT, LIT, COMMAXT, COMMA_WORD
        .long LIT, SET_TOP_WL, COMMAXT, CEXIT, EXIT

/* ' ( -- xt ) Find word in dictionary or abort */
    head TICK, "'", docolon
        .long BL_WORD, WORD, FIND, ZEROEQUAL
        .long XSQUOTE
        .byte 1
        .ascii "?"
        .balign 4
        .long QABORT, EXIT

/* CHAR ( -- char ) Parse ASCII char */
    head CHAR_WORD, "CHAR", docolon
        .long BL_WORD, WORD, CHARPLUS, CFETCH, EXIT

/* [CHAR] ( -- ) Compile char literal */
    immed BRACCHAR, "[CHAR]", docolon
        .long CHAR_WORD, LIT, LIT, COMMAXT, COMMA_WORD, EXIT

/* ( ( -- ) Skip comment until ) */
    immed PAREN, "(", docolon
        .long LIT, ')', WORD, DROP, EXIT

/* .( ( -- ) Print string until ) immediately */
    immed DOTPAREN, ".(", docolon
        .long LIT, ')', WORD, COUNT, TYPE, EXIT

/* \ ( -- ) Skip rest of line (or to next 64-char boundary when BLK @ > 0) */
    immed BACKSLASH, "\\", docolon
#if ENABLE_BLOCK
        .long BLK_WORD, FETCH, QBRANCH, 1f
        .long TOIN, FETCH, LIT, 64, SLASH, ONEPLUS, LIT, 64, STAR
        .long LIT, 1024, MIN_WORD, TOIN, STORE, EXIT
1:
#endif
        .long TICKSOURCE, CELLPLUS, FETCH, TOIN, STORE, EXIT

/* HIDE ( -- ) Hide latest definition */
    head HIDE, "HIDE", docolon
        .long LASTNFA_WORD, FETCH, DUP, CFETCH, LIT, 0x80, ORR_WORD
        .long SWOP, CSTORE, EXIT

/* REVEAL ( -- ) Reveal latest definition */
    head REVEAL, "REVEAL", docolon
        .long LASTNFA_WORD, FETCH, DUP, CFETCH, LIT, 0x7F, ANDD
        .long SWOP, CSTORE, EXIT

/* IMMEDIATE ( -- ) Make last definition immediate */
    head IMMEDIATE, "IMMEDIATE", docolon
        .long LIT, 1, LASTNFA_WORD, FETCH, ONEMINUS, CSTORE, EXIT

/* [ ( -- ) Enter interpretive mode */
    immed LEFTBRACKET, "[", docolon
        .long LIT, 0, STATE_WORD, STORE, EXIT

/* ] ( -- ) Enter compiling mode */
    head RIGHTBRACKET, "]", docolon
        .long LIT, -1, STATE_WORD, STORE, EXIT

/* LITERAL ( x -- ) Compile literal if in compile state */
    immed LITERAL, "LITERAL", docolon
        .long STATE_WORD, FETCH, QBRANCH, 1f
        .long LIT, LIT, COMMAXT, COMMA_WORD
1:      .long EXIT

/* CREATE ( -- ) Create empty dictionary entry in CURRENT wordlist */
    head CREATE, "CREATE", docolon
        .long ALIGN_WORD
        .long CURRENT_WORD, FETCH, FETCH, COMMA_WORD /* LFA = prev head of CURRENT */
        .long LIT, 0, CCOMMA                         /* flags = 0 */
        .long HERE_WORD, DUP, CURRENT_WORD, FETCH, STORE
        .long LASTNFA_WORD, STORE                    /* LASTNFA = new NFA */
        .long BL_WORD, WORD, CFETCH, CHARPLUS, ALLOT_WORD
        .long ALIGN_WORD
        .long LIT, docreate, COMMACF, EXIT

/* : ( -- ) Begin a colon definition */
    head COLON, ":", docolon
        .long CREATE, HIDE, RIGHTBRACKET, STORCOLON, EXIT

/* ; ( -- ) End a colon definition */
    immed SEMICOLON, ";", docolon
#if ENABLE_LOCALS
        .long LIT, 0, LOCALN_WORD, STORE
#endif
        .long REVEAL, CEXIT, LEFTBRACKET, EXIT

/* (DOES>) ( -- ) Runtime action of DOES> */
    head XDOES, "(DOES>)", docolon
        .long RFROM, LASTNFA_WORD, FETCH, NFATOCFA, STORECF, EXIT

/* DOES> ( -- ) Change action of latest word */
    immed DOES, "DOES>", docolon
#if ENABLE_LOCALS
        .long LIT, 0, LOCALN_WORD, STORE
#endif
        .long LIT, XDOES, COMMAXT
        .long LIT, dodoes, COMMACF, EXIT

/* ['] ( -- ) Find word & compile as literal */
    immed BRACTICK, "[\']", docolon
        .long TICK, LIT, LIT, COMMAXT, COMMA_WORD, EXIT

/* POSTPONE ( -- ) Postpone word compilation */
    immed POSTPONE, "POSTPONE", docolon
        .long BL_WORD, WORD, FIND, DUP, ZEROEQUAL
        .long XSQUOTE
        .byte 1
        .ascii "?"
        .balign 4
        .long QABORT, ZEROLESS, QBRANCH, 1f
        /* non-immediate: compile LIT xt COMMAXT */
        .long LIT, LIT, COMMAXT, COMMA_WORD
        .long LIT, COMMAXT, COMMAXT, BRANCH, 2f
1:      /* immediate: compile xt directly */
        .long COMMAXT
2:      .long EXIT

/* RECURSE ( -- ) Recurse current definition */
    immed RECURSE, "RECURSE", docolon
        .long LASTNFA_WORD, FETCH, NFATOCFA, COMMAXT, EXIT

/* VARIABLE ( -- ) Define a Forth variable */
    head VARIABLE, "VARIABLE", docolon
        .long CREATE, LIT, 1, CELLS_WORD, ALLOT_WORD, EXIT

/* CONSTANT ( n -- ) Define a Forth constant */
    head CONSTANT, "CONSTANT", docolon
        .long CREATE, COMMA_WORD
        .long LIT, docon, LASTNFA_WORD, FETCH, NFATOCFA, STORECF, EXIT

/* USER ( n -- ) Define a Forth user variable */
    head USER, "USER", docolon
        .long CREATE, COMMA_WORD
        .long LIT, douser, LASTNFA_WORD, FETCH, NFATOCFA, STORECF, EXIT

#if ENABLE_LOCALS
/* LOCALS WORD SET (ANS 94 / Forth 2012) ============================ */

/* LOCAL-FIND ( c-addr u -- offset true | false )
 * Search compile-time local table at 0x20000800 (16 x 32-byte entries)
 */
    head LOCAL_FIND, "LOCAL-FIND", docolon
        .long LOCALN_WORD, FETCH, DUP, QBRANCH, 4f
        .long LIT, 0, XDO
1:      .long II, LIT, 5, LSHIFT, LIT, 0x20000800, PLUS
        .long DUP, CFETCH
        .long ROT, DUP, TOR
        .long EQUAL, QBRANCH, 2f
        .long TWODUP, CHARPLUS, RFETCH, SEQUAL, ZEROEQUAL, QBRANCH, 2f
        /* Match: stack is c-addr entry, R: u */
        .long RFROM, DROP, NIP
        .long LIT, 31, PLUS, CFETCH, CELLS_WORD, LIT, -1
        .long UNLOOP_WORD, EXIT
2:      /* Mismatch: stack is c-addr entry, R: u */
        .long DROP, RFROM
        .long XLOOP, 1b
        .long TWODROP, LIT, 0, EXIT
4:      /* LOCAL# == 0: stack is c-addr u 0 */
        .long NIP, NIP, EXIT

/* (ADD-LOCAL) ( c-addr u -- ) Append local name to compile-time table */
    head ADD_LOCAL, "(ADD-LOCAL)", docolon
        .long LOCALN_WORD, FETCH, LIT, 16, LESS, ZEROEQUAL
        .long XSQUOTE
        .byte 7
        .ascii "LOCALS?"
        .balign 4
        .long QABORT
        .long DUP, LIT, 31, LESS, ZEROEQUAL
        .long XSQUOTE
        .byte 7
        .ascii "LOCALS?"
        .balign 4
        .long QABORT
        .long LOCALN_WORD, FETCH, LIT, 5, LSHIFT, LIT, 0x20000800, PLUS
        .long DUP, TOR, TOCOUNTED
        .long LOCALN_WORD, FETCH, ONEPLUS, DUP, LOCALN_WORD, STORE
        .long RFROM, LIT, 31, PLUS, CSTORE, EXIT

/* (EMIT-LALLOC) ( n_init n_total -- ) Emit (LALLOC) + packed inline param */
    head EMIT_LALLOC, "(EMIT-LALLOC)", docolon
        .long DUP, QBRANCH, 1f
        .long SWOP, LIT, 16, LSHIFT, ORR_WORD
        .long LIT, XLOCAL_ALLOC, COMMAXT, COMMA_WORD, EXIT
1:      .long TWODROP, EXIT

/* (LOCAL) ( c-addr u -- ) ANS 94 / Forth 2012 base local declarator */
    head PAREN_LOCAL, "(LOCAL)", docolon
        .long DUP, QBRANCH, 1f
        .long ADD_LOCAL, EXIT
1:      /* u = 0: finalize ANS 94 reverse-order slots and emit (LALLOC) */
        .long TWODROP, LOCALN_WORD, FETCH, DUP, QBRANCH, 3f
        .long DUP, LIT, 0, XDO
2:      .long DUP, II, MINUS
        .long II, LIT, 5, LSHIFT, LIT, 0x2000081F, PLUS, CSTORE
        .long XLOOP, 2b
        .long DUP, EMIT_LALLOC, EXIT
3:      .long DROP, EXIT

/* LOCALS| ( "name1" ... "namen" "|" -- ) ANS 94 LOCALS-EXT */
    immed LOCALS_BAR, "LOCALS|", docolon
1:      .long BL_WORD, WORD, COUNT
        .long DUP, ZEROEQUAL, QBRANCH, 2f
        .long TWODROP, LIT, 0, DUP, PAREN_LOCAL, EXIT
2:      .long DUP, LIT, 1, EQUAL, QBRANCH, 3f
        .long OVERR, CFETCH, LIT, '|', EQUAL, QBRANCH, 3f
        .long TWODROP, LIT, 0, DUP, PAREN_LOCAL, EXIT
3:      .long PAREN_LOCAL, BRANCH, 1b

/* {: ( "a b | c -- d :}" -- ) Forth 2012 LOCALS-EXT */
    immed BRACE_COLON, "{:", docolon
        .long LIT, 0, LIT, 0           /* n_init=0, mode=0 */
1:      .long BL_WORD, WORD, COUNT     /* n_init mode addr u */
        .long DUP, ZEROEQUAL, QBRANCH, 2f
        .long TWODROP, BRANCH, 9f
2:      /* Check ":}" terminator */
        .long DUP, LIT, 2, EQUAL, QBRANCH, 3f
        .long OVERR, CFETCH, LIT, ':', EQUAL, TOR
        .long OVERR, CHARPLUS, CFETCH, LIT, '}', EQUAL, RFROM, ANDD, QBRANCH, 3f
        .long TWODROP, BRANCH, 9f
3:      /* Check "|" uninitialized locals separator */
        .long DUP, LIT, 1, EQUAL, QBRANCH, 4f
        .long OVERR, CFETCH, LIT, '|', EQUAL, QBRANCH, 4f
        .long TWODROP, DROP, LIT, 1, BRANCH, 1b
4:      /* Check "--" output comment separator */
        .long DUP, LIT, 2, EQUAL, QBRANCH, 5f
        .long OVERR, CFETCH, LIT, '-', EQUAL, TOR
        .long OVERR, CHARPLUS, CFETCH, LIT, '-', EQUAL, RFROM, ANDD, QBRANCH, 5f
        .long TWODROP, DROP, LIT, 2, BRANCH, 1b
5:      /* Identifier: dispatch on mode (stack: n_init mode addr u) */
        .long ROT, DUP, QBRANCH, 6f           /* mode == 0: init local */
        .long DUP, LIT, 1, EQUAL, QBRANCH, 8f /* mode != 1 -> mode == 2: comment */
        /* mode == 1: zero-init local (stack: n_init addr u 1) */
        .long TOR, ADD_LOCAL, RFROM, BRANCH, 1b
6:      /* mode == 0: init local (stack: n_init addr u 0) */
        .long TOR, ADD_LOCAL, ONEPLUS, RFROM, BRANCH, 1b
8:      /* mode == 2: output comment, ignore (stack: n_init addr u 2) */
        .long TOR, TWODROP, RFROM, BRANCH, 1b
9:      /* Finish: stack is n_init mode */
        .long DROP, LOCALN_WORD, FETCH, EMIT_LALLOC, EXIT

/* TO ( x "<spaces>name" -- ) Store into a local variable, VALUE, or 2VALUE */
    immed TO_WORD, "TO", docolon
        .long BL_WORD, WORD
        .long STATE_WORD, FETCH, QBRANCH, 2f
        .long DUP, COUNT, LOCAL_FIND, QBRANCH, 2f
        .long NIP, LIT, XLOCAL_STORE, COMMAXT, COMMA_WORD, EXIT
2:      .long FIND, QBRANCH, 1f
        .long TOBODY
        /* Check single-cell VALUE (body: LIT addr FETCH EXIT) */
        .long DUP, LIT, 8, PLUS, FETCH, LIT, FETCH, EQUAL, QBRANCH, 4f
        .long CELLPLUS, FETCH                  /* data_addr */
        .long STATE_WORD, FETCH, QBRANCH, 31f
        .long LIT, LIT, COMMAXT, COMMA_WORD
        .long LIT, STORE, COMMAXT, EXIT
31:     .long STORE, EXIT
4:
#if ENABLE_DOUBLE
        /* Check double-cell 2VALUE (body: LIT addr TWOFETCH EXIT) */
        .long DUP, LIT, 8, PLUS, FETCH, LIT, TWOFETCH, EQUAL, QBRANCH, 1f
        .long CELLPLUS, FETCH                  /* data_addr */
        .long STATE_WORD, FETCH, QBRANCH, 3f
        .long LIT, LIT, COMMAXT, COMMA_WORD
        .long LIT, TWOSTORE, COMMAXT, EXIT
3:      .long TWOSTORE, EXIT
#endif
1:      .long DROP, LIT, -1
        .long XSQUOTE
        .byte 3
        .ascii "TO?"
        .balign 4
        .long QABORT, EXIT
#endif /* ENABLE_LOCALS */

/* CONTROL STRUCTURES =============================================== */

/* IF ( -- adrs ) */
    immed IFF, "IF", docolon
        .long LIT, QBRANCH, COMMABRANCH
        .long HERE_WORD, DUP, COMMADEST, EXIT

/* THEN ( adrs -- ) */
    immed THEN, "THEN", docolon
        .long HERE_WORD, SWOP, STOREDEST, EXIT

/* ELSE ( adrs1 -- adrs2 ) */
    immed ELSE, "ELSE", docolon
        .long LIT, BRANCH, COMMABRANCH
        .long HERE_WORD, DUP, COMMADEST
        .long SWOP, THEN, EXIT

/* BEGIN ( -- adrs ) */
    immed BEGIN, "BEGIN", docolon
        .long HERE_WORD, EXIT

/* UNTIL ( adrs -- ) */
    immed UNTIL, "UNTIL", docolon
        .long LIT, QBRANCH, COMMABRANCH, COMMADEST, EXIT

/* AGAIN ( adrs -- ) */
    immed AGAIN, "AGAIN", docolon
        .long LIT, BRANCH, COMMABRANCH, COMMADEST, EXIT

/* WHILE ( -- adrs ) */
    immed WHILE, "WHILE", docolon
        .long IFF, EXIT

/* REPEAT ( adrs1 adrs2 -- ) */
    immed REPEAT, "REPEAT", docolon
        .long SWOP, AGAIN, THEN, EXIT

/* >L ( x -- ) Push to leave stack */
    head TOL, ">L", docolon
        .long LP_WORD, FETCH, LIT, -4, PLUS, DUP, LP_WORD, STORE, STORE, EXIT

/* L> ( -- x ) Pop from leave stack */
    head LFROM, "L>", docolon
        .long LP_WORD, FETCH, DUP, FETCH, SWOP, LIT, 4, PLUS, LP_WORD, STORE, EXIT

/* DO ( limit init -- ) ( R: -- limit init ) */
    immed DO_WORD, "DO", docolon
        .long LIT, XDO, COMMAXT, HERE_WORD
        .long LIT, 0, TOL, EXIT

/* ENDLOOP ( adrs xt -- ) Common factor for LOOP and +LOOP */
    head ENDLOOP, "ENDLOOP", docolon
        .long COMMABRANCH, COMMADEST
1:      .long LFROM, QDUP, QBRANCH, 2f
        .long THEN, BRANCH, 1b
2:      .long EXIT

/* LOOP ( adrs -- ) */
    immed LOOP_WORD, "LOOP", docolon
        .long LIT, XLOOP, ENDLOOP, EXIT

/* +LOOP ( adrs -- ) */
    immed PLUSLOOP, "+LOOP", docolon
        .long LIT, XPLUSLOOP, ENDLOOP, EXIT

/* LEAVE ( -- ) */
    immed LEAVE_WORD, "LEAVE", docolon
        .long LIT, UNLOOP_WORD, COMMAXT
        .long LIT, BRANCH, COMMABRANCH
        .long HERE_WORD, DUP, COMMADEST, TOL, EXIT

/* CASE ( -- ) */
    immed CASE_WORD, "CASE", docolon
        .long LIT, TRUE_WORD, COMMAXT, IFF, EXIT

/* OF ( -- ) */
    immed OF_WORD, "OF", docolon
        .long LIT, OVERR, COMMAXT, LIT, EQUAL, COMMAXT
        .long IFF, LIT, DROP, COMMAXT, EXIT

/* ENDOF ( -- ) */
    immed ENDOF_WORD, "ENDOF", docolon
        .long SWOP, THEN, ELSE, EXIT

/* ENDCASE ( -- ) */
    immed ENDCASE_WORD, "ENDCASE", docolon
        .long LIT, DROP, COMMAXT, THEN, EXIT

/* OUTER INTERPRETER & REPL ========================================= */

/* >NUMBER ( ud1 c-addr1 u1 -- ud2 c-addr2 u2 ) Convert string to number */
    head TONUMBER, ">NUMBER", docolon
1:      .long DUP, QBRANCH, 3f
        .long OVERR, CFETCH, DIGITQ
        .long ZEROEQUAL, QBRANCH, 2f, DROP, EXIT
2:      .long TOR, TWOSWAP, BASE_WORD, FETCH, UDSTAR
        .long RFROM, MPLUS, TWOSWAP
        .long LIT, 1, SLASHSTRING, BRANCH, 1b
3:      .long EXIT

/* WITHIN ( n1 min max -- flag ) min <= n1 < max */
    head WITHIN, "WITHIN", docolon
        .long OVERR, MINUS, TOR, MINUS, RFROM, ULESS, EXIT

/* ?NUMBER ( c-addr -- n -1 | c-addr 0 )
 * Convert counted string to number, supporting Forth 2012 prefixes:
 *   #dec, $hex, %bin, and 'c' character literals.
 */
    head QNUMBER, "?NUMBER", docolon
        .long DUP, COUNT                       /* c-addr str len */
        /* Check 'c' char literal (len == 3, str[0] == '\'', str[2] == '\'') */
        .long DUP, LIT, 3, EQUAL, QBRANCH, 3f
        .long OVERR, CFETCH, LIT, '\'', EQUAL, QBRANCH, 3f
        .long OVERR, LIT, 2, PLUS, CFETCH, LIT, '\'', EQUAL, QBRANCH, 3f
        .long DROP, CHARPLUS, CFETCH, NIP, LIT, -1, EXIT
3:      /* Save BASE and check #, $, % prefixes (len >= 2) */
        .long BASE_WORD, FETCH, TOR
        .long DUP, LIT, 2, LESS, QBRANCH, 4f
        .long BRANCH, 7f
4:      .long OVERR, CFETCH
        .long DUP, LIT, '#', EQUAL, QBRANCH, 5f
        .long DROP, LIT, 10, BASE_WORD, STORE, LIT, 1, SLASHSTRING, BRANCH, 7f
5:      .long DUP, LIT, '$', EQUAL, QBRANCH, 6f
        .long DROP, LIT, 16, BASE_WORD, STORE, LIT, 1, SLASHSTRING, BRANCH, 7f
6:      .long LIT, '%', EQUAL, QBRANCH, 7f
        .long LIT, 2, BASE_WORD, STORE, LIT, 1, SLASHSTRING
7:      /* stack: c-addr str' len'  R: saved_base */
        .long LIT, 0, DUP, TWOSWAP             /* c-addr 0 0 str' len' */
        .long QSIGN, TOR                       /* c-addr 0 0 str'' len''  R: base neg */
        .long DUP, ZEROEQUAL, QBRANCH, 8f
        /* Empty after prefix/sign -> fail */
        .long RFROM, DROP, RFROM, BASE_WORD, STORE
        .long TWODROP, TWODROP, LIT, 0, EXIT
8:      .long TONUMBER
        .long QBRANCH, 1f
        /* Unconverted characters: failure */
        .long RFROM, DROP, RFROM, BASE_WORD, STORE
        .long TWODROP, DROP, LIT, 0, EXIT
1:      /* All characters converted: success */
        .long TWODROP, NIP
        .long RFROM, QBRANCH, 2f, NEGATE
2:      .long RFROM, BASE_WORD, STORE
        .long LIT, -1, EXIT

/* INTERPRET ( c-addr u -- ) Outer text interpreter */
    head INTERPRET, "INTERPRET", docolon
        .long TICKSOURCE, TWOSTORE
        .long LIT, 0, TOIN, STORE
1:      .long BL_WORD, WORD, DUP, CFETCH, QBRANCH, 9f
#if ENABLE_LOCALS
        /* In compile state with active locals, check locals before dictionary */
        .long STATE_WORD, FETCH, LOCALN_WORD, FETCH, ANDD, QBRANCH, 2f
        .long DUP, COUNT, LOCAL_FIND, QBRANCH, 2f
        .long NIP, LIT, XLOCAL_FETCH, COMMAXT, COMMA_WORD, BRANCH, 1b
2:
#endif
        .long FIND, QDUP, QBRANCH, 3f
        /* Word found in dictionary: stack is xt 1 or xt -1 */
        .long LIT, 1, EQUAL, STATE_WORD, FETCH, ZEROEQUAL, ORR_WORD
        .long QBRANCH, 4f
        /* Execute immediately */
        .long EXECUTE, BRANCH, 1b
4:      /* Compile xt */
        .long COMMAXT, BRANCH, 1b
3:      /* Not in dictionary, attempt number conversion */
        .long QNUMBER, QBRANCH, 5f
        /* Number successfully parsed: stack is n */
        .long LITERAL, BRANCH, 1b
5:
#if ENABLE_DOUBLE
        /* Try double-cell literal ending with '.' (e.g. 100000000000. or -42.) */
        .long QDNUMBER, QBRANCH, 50f
        .long TWOLITERAL, BRANCH, 1b
50:
#endif
#if ENABLE_FLOAT
        /* In BASE 10, try floating-point literal if token contains 'E' or 'e' */
        .long BASE_WORD, FETCH, LIT, 10, EQUAL, QBRANCH, 51f
        .long DUP, COUNT, FLOAT_LIT_Q, QBRANCH, 51f
        .long DROP, FLITERAL_WORD, BRANCH, 1b
51:
#endif
        /* Undefined word: c-addr is on stack */
        .long COUNT, TYPE, LIT, '?', EMIT, CR_WORD, ABORT_WORD, EXIT
9:      /* End of line reached: drop c-addr and exit */
        .long DROP, EXIT

/* EVALUATE ( c-addr u -- ) Evaluate string in memory (saves/restores BLK) */
    head EVALUATE, "EVALUATE", docolon
        .long TICKSOURCE, TWOFETCH, TOR, TOR
        .long TOIN, FETCH, TOR
        .long SRCID_WORD, FETCH, TOR
        .long LIT, -1, SRCID_WORD, STORE
#if ENABLE_BLOCK
        .long BLK_WORD, FETCH, TOR
        .long LIT, 0, BLK_WORD, STORE
#endif
        .long INTERPRET
#if ENABLE_BLOCK
        .long RFROM, BLK_WORD, STORE
#endif
        .long RFROM, SRCID_WORD, STORE
        .long RFROM, TOIN, STORE
        .long RFROM, RFROM, TICKSOURCE, TWOSTORE
        .long EXIT

/* ACCEPT ( c-addr +n1 -- +n2 ) Line input from terminal */
    head ACCEPT_WORD, "ACCEPT", docode
        /* c-addr = [psp], +n1 = tos */
        ldr r2, [psp]          /* buffer */
        movs r3, #0            /* char count */
1:      push {r0-r3, lr}
        bl forth_rx_char
        mov r8, r0
        pop {r0-r3, lr}

        /* Check for CR (13) */
        cmp r8, #13
        beq 2f

        /* Check for LF (10): ignore if buffer is empty (e.g. after CR) */
        cmp r8, #10
        beq 4f

        /* Check for Backspace (8) or DEL (127) */
        cmp r8, #8
        beq 3f
        cmp r8, #127
        beq 3f

        /* Normal printable character */
        cmp r3, tos
        bge 1b                 /* buffer full, ignore */
        strb r8, [r2, r3]
        adds r3, r3, #1

        /* Echo character */
        push {r0-r3, lr}
        mov r0, r8
        bl forth_tx_char
        pop {r0-r3, lr}
        b 1b

4:      /* LF received: ignore if buffer is empty */
        cmp r3, #0
        beq 1b
        b 2f

3:      /* Backspace */
        cmp r3, #0
        ble 1b
        subs r3, r3, #1
        /* Echo backspace-space-backspace */
        push {r0-r3, lr}
        mov r0, #8
        bl forth_tx_char
        mov r0, #' '
        bl forth_tx_char
        mov r0, #8
        bl forth_tx_char
        pop {r0-r3, lr}
        b 1b

2:      /* CR/LF completed */
        push {r0-r3, lr}
        mov r0, #13
        bl forth_tx_char
        mov r0, #10
        bl forth_tx_char
        pop {r0-r3, lr}

        mov tos, r3            /* count in TOS */
        adds psp, psp, #4      /* pop buffer addr */
        next

/* REFILL ( -- flag ) Refill input source buffer (FILE, BLOCK, or TIB) */
    head REFILL_WORD, "REFILL", docolon
#if ENABLE_FILE
        .long SRCID_WORD, FETCH, DUP, LIT, 0, GREATER, QBRANCH, 10f
        .long LIT, FILE_LINE_BUF, LIT, 255, ROT, READ_LINE
        .long QBRANCH, 11f
        /* I/O error -> drop u2 flag, return FALSE */
        .long TWODROP, FALSE_WORD, EXIT
11:     .long QBRANCH, 12f
        /* Line read -> set 'SOURCE = (FILE_LINE_BUF, u2), >IN = 0, return TRUE */
        .long LIT, FILE_LINE_BUF, SWOP, TICKSOURCE, TWOSTORE
        .long LIT, 0, TOIN, STORE, TRUE_WORD, EXIT
12:     .long DROP, FALSE_WORD, EXIT
10:     .long DROP
#endif
#if ENABLE_BLOCK
        .long BLK_WORD, FETCH, QDUP, QBRANCH, 1f
        .long ONEPLUS, DUP, BLK_WORD, STORE
        .long BLOCK_WORD, LIT, 1024, TICKSOURCE, TWOSTORE
        .long LIT, 0, TOIN, STORE, TRUE_WORD, EXIT
1:
#endif
        .long TICKSOURCE, FETCH, TIB_WORD, EQUAL, QBRANCH, 2f
        .long TIB_WORD, DUP, TIBSIZE_WORD, ACCEPT_WORD
        .long TICKSOURCE, TWOSTORE
        .long LIT, 0, TOIN, STORE, TRUE_WORD, EXIT
2:      .long FALSE_WORD, EXIT

/* QUIT ( -- ) Reset and enter outer interpreter REPL */
    head QUIT, "QUIT", docolon
        .long R0_WORD, RSP_STORE
        .long LIT, 0, STATE_WORD, STORE
#if ENABLE_LOCALS
        .long LIT, 0, LOCALN_WORD, STORE
        .long LIT, 0x20001000, LOCSP_WORD, STORE
#endif
        .long LIT, 0, HANDLER_WORD, STORE
        .long LIT, 0, SRCID_WORD, STORE
#if ENABLE_BLOCK
        .long LIT, 0, BLK_WORD, STORE
#endif
#if ENABLE_FLOAT
        .long LIT, 0x20000800, FSP_WORD, STORE
#endif
1:      .long TIB_WORD, DUP, TIBSIZE_WORD, ACCEPT_WORD
        .long INTERPRET
        .long STATE_WORD, FETCH, ZEROEQUAL, QBRANCH, 2f
        .long XSQUOTE
        .byte 3
        .ascii " ok"
        .balign 4
        .long TYPE, CR_WORD
2:      .long BRANCH, 1b

/* RSP! ( a-addr -- ) Set return stack pointer */
    head RSP_STORE, "RP!", docode
        mov rsp, tos
        ldr tos, [psp], #4
        next

/* PSP! ( a-addr -- ) Set parameter stack pointer */
    head PSP_STORE, "SP!", docode
        mov psp, tos
        movs tos, #0
        next

/* DEPTH ( -- +n ) Number of single-cell items on parameter stack */
    head DEPTH_WORD, "DEPTH", docolon
        .long PSP_FETCH, S0_WORD, SWOP, MINUS
        .long TWOSLASH, TWOSLASH, ONEMINUS, EXIT

/* MOVE ( addr1 addr2 u -- ) Copy u address units handling overlap */
    head MOVE_WORD, "MOVE", docolon
        .long TOR, TWODUP, ULESS, QBRANCH, 1f
        .long RFROM, CMOVEUP, EXIT
1:      .long RFROM, CMOVE, EXIT

/* EXCEPTION WORD SET (ANS 94 / Forth 2012) ========================= */

/* CATCH ( i*x xt -- j*x 0 | i*x n ) Execute xt with exception frame */
    head CATCH_WORD, "CATCH", docolon
        .long PSP_FETCH, TOR           /* R: sp_saved */
#if ENABLE_LOCALS
        .long LOCSP_WORD, FETCH, TOR   /* R: sp_saved locsp_saved */
#endif
#if ENABLE_FLOAT
        .long FSP_WORD, FETCH, TOR     /* R: sp_saved [locsp] fsp_saved */
#endif
        .long HANDLER_WORD, FETCH, TOR /* R: sp_saved [locsp] [fsp] prev_handler */
        .long RSP_FETCH, HANDLER_WORD, STORE
        .long EXECUTE
        .long RFROM, HANDLER_WORD, STORE
#if ENABLE_FLOAT
        .long RFROM, DROP              /* drop fsp_saved */
#endif
#if ENABLE_LOCALS
        .long RFROM, DROP              /* drop locsp_saved */
#endif
        .long RFROM, DROP              /* drop sp_saved */
        .long LIT, 0, EXIT

/* THROW ( k*x n -- k*x | i*x n ) Raise exception n (0 = no-op) */
    head THROW_WORD, "THROW", docolon
        .long QDUP, QBRANCH, 9f
        .long HANDLER_WORD, FETCH, QBRANCH, 1f
        /* Caught by active CATCH frame */
        .long HANDLER_WORD, FETCH, RSP_STORE
        .long RFROM, HANDLER_WORD, STORE
#if ENABLE_FLOAT
        .long RFROM, FSP_WORD, STORE
#endif
#if ENABLE_LOCALS
        .long RFROM, LOCSP_WORD, STORE
#endif
        .long RFROM, SWOP, TOR         /* R: n; TOS = sp_saved */
        .long PSP_STORE, DROP          /* restore PSP; pop saved xt slot */
        .long RFROM, NIP, EXIT         /* replace xt slot with n */
1:      /* Uncaught exception */
        .long DUP, LIT, -1, EQUAL, OVERR, LIT, -2, EQUAL, ORR_WORD, QBRANCH, 2f
        .long DROP, S0_WORD, PSP_STORE, QUIT, EXIT
2:      .long XSQUOTE
        .byte 6
        .ascii "THROW "
        .balign 4
        .long TYPE, DOT, CR_WORD
        .long S0_WORD, PSP_STORE, QUIT, EXIT
9:      .long EXIT

/* ABORT ( -- ) Perform -1 THROW (or reset stacks & QUIT if uncaught) */
    head ABORT_WORD, "ABORT", docolon
        .long LIT, -1, THROW_WORD, EXIT

/* (ABORT") ( flag c-addr u -- ) Runtime for ABORT" */
    head XABORTQ, "(ABORT\")", docolon
        .long ROT, QBRANCH, 1f
        .long HANDLER_WORD, FETCH, QBRANCH, 2f
        .long TWODROP, LIT, -2, THROW_WORD, EXIT
2:      .long TYPE, CR_WORD, LIT, -2, THROW_WORD, EXIT
1:      .long TWODROP, EXIT

/* ABORT" ( "ccc<quote>" -- ) Compile conditional abort with message */
    immed ABORTQ, "ABORT\"", docolon
        .long SQUOTE
        .long LIT, XABORTQ, COMMAXT, EXIT

/* ?ABORT ( flag c-addr u -- ) Internal abort helper */
    head QABORT, "?ABORT", docolon
        .long XABORTQ, EXIT

/* ENV= ( c-addr1 u1 c-addr2 u2 -- c-addr1 u1 flag ) Helper for ENVIRONMENT? */
    head ENV_EQ, "ENV=", docolon
        .long TOR
        .long OVERR, RFETCH, EQUAL, QBRANCH, 1f
        .long ROT, DUP, TOR
        .long SWOP, ROT, DUP, TOR
        .long SEQUAL, ZEROEQUAL
        .long RFROM, RFROM, SWOP, ROT
        .long RFROM, DROP, EXIT
1:      .long RFROM, DROP, DROP, LIT, 0, EXIT

/* ENVIRONMENT? ( c-addr u -- false | i*x true ) Query system environment */
    head ENVIRONMENTQ, "ENVIRONMENT?", docolon
        .long XSQUOTE
        .byte 17
        .ascii "ADDRESS-UNIT-BITS"
        .balign 4
        .long ENV_EQ, QBRANCH, 1f
        .long TWODROP, LIT, 8, TRUE_WORD, EXIT
1:      .long XSQUOTE
        .byte 7
        .ascii "FLOORED"
        .balign 4
        .long ENV_EQ, QBRANCH, 2f
        .long TWODROP, FALSE_WORD, TRUE_WORD, EXIT
2:      .long XSQUOTE
        .byte 8
        .ascii "MAX-CHAR"
        .balign 4
        .long ENV_EQ, QBRANCH, 3f
        .long TWODROP, LIT, 255, TRUE_WORD, EXIT
3:      .long XSQUOTE
        .byte 5
        .ascii "MAX-N"
        .balign 4
        .long ENV_EQ, QBRANCH, 4f
        .long TWODROP, LIT, 0x7FFFFFFF, TRUE_WORD, EXIT
4:      .long XSQUOTE
        .byte 5
        .ascii "MAX-U"
        .balign 4
        .long ENV_EQ, QBRANCH, 5f
        .long TWODROP, LIT, -1, TRUE_WORD, EXIT
5:      .long XSQUOTE
        .byte 15
        .ascii "/COUNTED-STRING"
        .balign 4
        .long ENV_EQ, QBRANCH, 6f
        .long TWODROP, LIT, 255, TRUE_WORD, EXIT
6:      .long XSQUOTE
        .byte 5
        .ascii "/HOLD"
        .balign 4
        .long ENV_EQ, QBRANCH, 7f
        .long TWODROP, LIT, 1024, TRUE_WORD, EXIT
7:      .long XSQUOTE
        .byte 4
        .ascii "/PAD"
        .balign 4
        .long ENV_EQ, QBRANCH, 8f
        .long TWODROP, LIT, 1024, TRUE_WORD, EXIT
8:      .long XSQUOTE
        .byte 11
        .ascii "STACK-CELLS"
        .balign 4
        .long ENV_EQ, QBRANCH, 9f
        .long TWODROP, LIT, 128, TRUE_WORD, EXIT
9:      .long XSQUOTE
        .byte 18
        .ascii "RETURN-STACK-CELLS"
        .balign 4
        .long ENV_EQ, QBRANCH, 10f
        .long TWODROP, LIT, 512, TRUE_WORD, EXIT
10:     .long XSQUOTE
        .byte 4
        .ascii "CORE"
        .balign 4
        .long ENV_EQ, QBRANCH, 101f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
101:    .long XSQUOTE
        .byte 8
        .ascii "CORE-EXT"
        .balign 4
        .long ENV_EQ, QBRANCH, 11f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
11:     .long XSQUOTE
        .byte 9
        .ascii "EXCEPTION"
        .balign 4
        .long ENV_EQ, QBRANCH, 12f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
12:     .long XSQUOTE
        .byte 12
        .ascii "SEARCH-ORDER"
        .balign 4
        .long ENV_EQ, QBRANCH, 13f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
13:
#if ENABLE_LOCALS
        .long XSQUOTE
        .byte 6
        .ascii "LOCALS"
        .balign 4
        .long ENV_EQ, QBRANCH, 14f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
#endif
14:
#if ENABLE_BLOCK
        .long XSQUOTE
        .byte 5
        .ascii "BLOCK"
        .balign 4
        .long ENV_EQ, QBRANCH, 15f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
15:     .long XSQUOTE
        .byte 9
        .ascii "BLOCK-EXT"
        .balign 4
        .long ENV_EQ, QBRANCH, 16f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
#endif
16:     .long XSQUOTE
        .byte 8
        .ascii "FACILITY"
        .balign 4
        .long ENV_EQ, QBRANCH, 161f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
161:
#if ENABLE_FACILITY_EXT
        .long XSQUOTE
        .byte 12
        .ascii "FACILITY-EXT"
        .balign 4
        .long ENV_EQ, QBRANCH, 17f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
#endif
17:
#if ENABLE_FLOAT
        .long XSQUOTE
        .byte 8
        .ascii "FLOATING"
        .balign 4
        .long ENV_EQ, QBRANCH, 18f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
18:     .long XSQUOTE
        .byte 14
        .ascii "FLOATING-STACK"
        .balign 4
        .long ENV_EQ, QBRANCH, 19f
        .long TWODROP, LIT, 256, TRUE_WORD, EXIT
#endif
19:
#if ENABLE_DOUBLE
        .long XSQUOTE
        .byte 6
        .ascii "DOUBLE"
        .balign 4
        .long ENV_EQ, QBRANCH, 20f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
20:     .long XSQUOTE
        .byte 10
        .ascii "DOUBLE-EXT"
        .balign 4
        .long ENV_EQ, QBRANCH, 21f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
#endif
21:
#if ENABLE_STRING
        .long XSQUOTE
        .byte 6
        .ascii "STRING"
        .balign 4
        .long ENV_EQ, QBRANCH, 22f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
22:     .long XSQUOTE
        .byte 10
        .ascii "STRING-EXT"
        .balign 4
        .long ENV_EQ, QBRANCH, 23f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
#endif
23:
#if ENABLE_TOOLS
        .long XSQUOTE
        .byte 5
        .ascii "TOOLS"
        .balign 4
        .long ENV_EQ, QBRANCH, 24f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
#endif
24:
#if ENABLE_MEMORY
        .long XSQUOTE
        .byte 12
        .ascii "MEMORY-ALLOC"
        .balign 4
        .long ENV_EQ, QBRANCH, 25f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
#endif
25:
#if ENABLE_XCHAR
        .long XSQUOTE
        .byte 5
        .ascii "XCHAR"
        .balign 4
        .long ENV_EQ, QBRANCH, 26f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
26:     .long XSQUOTE
        .byte 9
        .ascii "XCHAR-EXT"
        .balign 4
        .long ENV_EQ, QBRANCH, 27f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
#endif
27:
#if ENABLE_FILE
        .long XSQUOTE
        .byte 4
        .ascii "FILE"
        .balign 4
        .long ENV_EQ, QBRANCH, 28f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
28:     .long XSQUOTE
        .byte 8
        .ascii "FILE-EXT"
        .balign 4
        .long ENV_EQ, QBRANCH, 29f
        .long TWODROP, TRUE_WORD, TRUE_WORD, EXIT
#endif
29:     .long TWODROP, FALSE_WORD, EXIT

/* WORDS ( -- ) List words in top wordlist of search order */
    head WORDS, "WORDS", docolon
        .long ORDERN_WORD, FETCH, DUP, QBRANCH, 2f
        .long ONEMINUS, CELLS_WORD, CONTEXT_WORD, PLUS, FETCH, FETCH
1:      .long DUP, QBRANCH, 2f
        .long DUP, COUNT, LIT, 0x7F, ANDD, TYPE, SPACE_WORD
        .long NFATOLFA, FETCH, BRANCH, 1b
2:      .long DROP, CR_WORD, EXIT

/* COLD ( -- ) Cold start */
    head COLD, "COLD", docolon
        .long CR_WORD
        .long XSQUOTE
        .byte (banner_str_end - banner_str_start)
banner_str_start:
        .ascii "CamelForth Cortex-M4 v1.0 ("
        .ascii TARGET_MCU_NAME
        .ascii " DTC 32-bit)"
banner_str_end:
        .balign 4
        .long TYPE, CR_WORD
        .long XSQUOTE
        .byte (help_str_end - help_str_start)
help_str_start:
        .ascii "Type WORDS to list words"
help_str_end:
        .balign 4
        .long TYPE, CR_WORD
        .long ABORT_WORD, EXIT

/* EXTENSIONS ======================================================= */

/* .N ( u -- ) Print unsigned integer with no trailing space (for ANSI CSI) */
    head DOT_N, ".N", docolon
        .long LIT, 0, LESSNUM, NUMS, NUMGREATER, TYPE, EXIT

/* AT-XY ( col row -- ) Position VT100 cursor (0-based col, row -> 1-based ESC[r;cH) */
    head AT_XY, "AT-XY", docolon
        .long LIT, 27, EMIT, LIT, '[', EMIT
        .long ONEPLUS, DOT_N, LIT, ';', EMIT
        .long ONEPLUS, DOT_N, LIT, 'H', EMIT, EXIT

/* PAGE ( -- ) Clear VT100 terminal screen and home cursor (FACILITY) */
    head PAGE_WORD, "PAGE", docolon
        .long XSQUOTE
        .byte 7
        .ascii "\x1b[2J\x1b[H"
        .balign 4
        .long TYPE, EXIT

/* SAVEU ( -- ) Preserve current DP and LATEST into initial UINIT table */
    head SAVEU, "SAVEU", docolon
        .long HERE_WORD, UINIT_WORD, LIT, 4 * 4, PLUS, STORE
        .long LATEST_WORD, FETCH, UINIT_WORD, LIT, 7 * 4, PLUS, STORE
        .long EXIT

/* Include Remaining CORE-EXT Words (49/49 = 100%) */
#include "forth_core_ext.inc"

#if ENABLE_FLASH_DICT
/* Include Persistent Flash Extended Dictionary Words */
#include "forth_flash.inc"
#endif

#if ENABLE_SD
/* Include microSD HAL & Read-Only Partition Inspector */
#include "forth_sd.inc"
#endif

#if ENABLE_BLOCK
/* Include Forth 2012 BLOCK & BLOCK-EXT Word Sets */
#include "forth_block.inc"
#endif

#if ENABLE_EDITOR
/* Include VT100 16x64 Full-Screen Block Editor */
#include "forth_editor.inc"
#endif

#if ENABLE_FLOAT
/* Include Hardware FPv4-SP FLOAT & Core FLOAT-EXT Word Sets */
#include "forth_float.inc"
#endif

#if ENABLE_DOUBLE
/* Include ANS 94 / Forth 2012 DOUBLE & DOUBLE-EXT Word Sets */
#include "forth_double.inc"
#endif

#if ENABLE_STRING
/* Include ANS 94 / Forth 2012 STRING & STRING-EXT Word Sets */
#include "forth_string.inc"
#endif

#if ENABLE_TOOLS
/* Include ANS 94 / Forth 2012 TOOLS (5/5) & TOOLS-EXT (without ASSEMBLER) */
#include "forth_tools.inc"
#endif

#if ENABLE_MEMORY
/* Include ANS 94 / Forth 2012 MEMORY Word Set (ALLOCATE, FREE, RESIZE) */
#include "forth_memory.inc"
#endif

#if ENABLE_XCHAR
/* Include Forth 2012 XCHAR (10/10) & XCHAR-EXT (11/11) UTF-8 Word Sets */
#include "forth_xchar.inc"
#endif

#if ENABLE_FILE
/* Include ANS 94 / Forth 2012 FILE (21/21) & FILE-EXT (8/8) over FAT32 */
#include "forth_file.inc"
#endif

#if ENABLE_FACILITY_EXT
/* Include Forth 2012 FACILITY-EXT (37/37 = 100%) */
#include "forth_facility_ext.inc"
#endif

/* ROM DICTIONARY TAIL & USER INITIALIZATION ======================== */

    .balign 4
    .global ROM_LATEST
ROM_LATEST:
    .long link                 /* points to NFA of last word (SAVEU) */

    .global ROM_ENDDICT
ROM_ENDDICT:
    .long .
