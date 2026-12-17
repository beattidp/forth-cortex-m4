/* forth_double.inc -- ANS Forth 94 / Forth 2012 DOUBLE (20/20) & DOUBLE-EXT (3/3)
 *
 * Already in forth_m4_high.inc (6 base): D+, D-, D<, DNEGATE, M* /, M+
 * Added here (14 base + 3 ext + ?DNUMBER):
 *   Base: 2CONSTANT, 2LITERAL, 2VARIABLE, D., D.R, D0<, D0=, D2*, D2/,
 *         D=, D>S, DABS, DMAX, DMIN
 *   Ext : 2ROT, 2VALUE, DU<
 */

/* ===================================================================
 * Fast Thumb-2 Double-Cell Primitives (D2*, D2/, DU<, 2ROT)
 * =================================================================== */

/* D2* ( d1 -- d2 ) Shift 64-bit double left by 1 bit */
    head D2STAR, "D2*", docode
        ldr   t1, [psp]         /* d_lo */
        adds  t1, t1, t1        /* d_lo << 1, carry out */
        adc   tos, tos, tos     /* (d_hi << 1) | carry */
        str   t1, [psp]
        next

/* D2/ ( d1 -- d2 ) Arithmetic shift 64-bit double right by 1 bit */
    head D2SLASH, "D2/", docode
        ldr   t1, [psp]         /* d_lo */
        asrs  tos, tos, #1      /* d_hi >> 1 (signed), carry = old bit 0 */
        rrx   t1, t1            /* rotate carry into bit 31 of d_lo */
        str   t1, [psp]
        next

/* DU< ( ud1 ud2 -- flag ) Unsigned 64-bit less-than */
    head DULESS, "DU<", docode
        ldr   t1, [psp], #4     /* lo2 */
        ldr   t2, [psp], #4     /* hi1 */
        ldr   r8, [psp], #4     /* lo1 */
        subs  r8, r8, t1        /* lo1 - lo2 */
        sbcs  t2, t2, tos       /* hi1 - hi2 - borrow */
        ite   cc                /* C == 0 (borrow) iff ud1 < ud2 */
        mvncc tos, #0
        movcs tos, #0
        next

/* 2ROT ( x1 x2 x3 x4 x5 x6 -- x3 x4 x5 x6 x1 x2 ) */
    head TWOROT, "2ROT", docode
        ldr   t1, [psp, #16]    /* x1 */
        ldr   t2, [psp, #12]    /* x2 */
        ldr   r8, [psp, #8]     /* x3 */
        ldr   r9, [psp, #4]     /* x4 */
        ldr   r10, [psp, #0]    /* x5 */
        str   r8, [psp, #16]    /* slot 5 = x3 */
        str   r9, [psp, #12]    /* slot 4 = x4 */
        str   r10, [psp, #8]    /* slot 3 = x5 */
        str   tos, [psp, #4]    /* slot 2 = x6 */
        str   t1, [psp, #0]     /* slot 1 = x1 */
        mov   tos, t2           /* tos    = x2 */
        next

/* ===================================================================
 * High-Level DOUBLE & DOUBLE-EXT Words
 * =================================================================== */

/* 2LITERAL ( x1 x2 -- ) Compile double-cell literal if STATE != 0 */
    immed TWOLITERAL, "2LITERAL", docolon
        .long STATE_WORD, FETCH, QBRANCH, 1f
        .long SWOP, LITERAL, LITERAL
1:      .long EXIT

/* 2CONSTANT ( x1 x2 "<spaces>name" -- ) Define double-cell constant */
    head TWOCONSTANT, "2CONSTANT", docolon
        .long CREATE, STORCOLON
        .long SWOP, LIT, LIT, COMMAXT, COMMA_WORD
        .long LIT, LIT, COMMAXT, COMMA_WORD
        .long CEXIT, EXIT

/* 2VARIABLE ( "<spaces>name" -- ) Define double-cell variable */
    head TWOVARIABLE, "2VARIABLE", docolon
        .long CREATE, LIT, 2, CELLS_WORD, ALLOT_WORD, EXIT

/* 2VALUE ( x1 x2 "<spaces>name" -- ) Define modifiable double-cell value */
    head TWOVALUE, "2VALUE", docolon
        .long ALIGN_WORD, HERE_WORD, TOR
        .long LIT, 2, CELLS_WORD, ALLOT_WORD
        .long RFETCH, TWOSTORE
        .long CREATE, STORCOLON
        .long LIT, LIT, COMMAXT, RFROM, COMMA_WORD
        .long LIT, TWOFETCH, COMMAXT, CEXIT, EXIT

/* D>S ( d -- n ) Convert double-cell to single-cell */
    head DTOS, "D>S", docolon
        .long DROP, EXIT

/* D0< ( d -- flag ) True if d < 0 */
    head DZEROLESS, "D0<", docolon
        .long NIP, ZEROLESS, EXIT

/* D0= ( d -- flag ) True if d == 0 */
    head DZEROEQ, "D0=", docolon
        .long ORR_WORD, ZEROEQUAL, EXIT

/* D= ( d1 d2 -- flag ) True if d1 == d2 */
    head DEQUAL, "D=", docolon
        .long ROT, EQUAL, TOR, EQUAL, RFROM, ANDD, EXIT

/* DABS ( d -- ud ) Absolute value of signed double */
    head DABS_WORD, "DABS", docolon
        .long DUP, QDNEGATE, EXIT

/* DMAX ( d1 d2 -- d3 ) Maximum of two signed doubles */
    head DMAX_WORD, "DMAX", docolon
        .long TWOOVER, TWOOVER, DLESS, QBRANCH, 1f
        .long TWOSWAP
1:      .long TWODROP, EXIT

/* DMIN ( d1 d2 -- d3 ) Minimum of two signed doubles */
    head DMIN_WORD, "DMIN", docolon
        .long TWOOVER, TWOOVER, DLESS, ZEROEQUAL, QBRANCH, 1f
        .long TWOSWAP
1:      .long TWODROP, EXIT

/* D.R ( d +n -- ) Print signed double right-justified in field of width +n */
    head DDOTR, "D.R", docolon
        .long TOR, TUCK, DABS_WORD
        .long LESSNUM, NUMS, ROT, SIGN, NUMGREATER
        .long RFROM, OVERR, MINUS, SPACES_WORD
        .long TYPE, EXIT

/* D. ( d -- ) Print signed double followed by space */
    head DDOT, "D.", docolon
        .long LIT, 0, DDOTR, SPACE_WORD, EXIT

/* ?DNUMBER ( c-addr -- d -1 | c-addr 0 )
 * Parse counted string ending with '.' as signed 64-bit double-cell integer.
 */
    head QDNUMBER, "?DNUMBER", docolon
        .long DUP, COUNT                       /* c-addr str len */
        .long DUP, LIT, 2, LESS, QBRANCH, 1f
        .long TWODROP, LIT, 0, EXIT
1:      .long TWODUP, PLUS, ONEMINUS, CFETCH, LIT, '.', EQUAL, QBRANCH, 2f
        /* Last char is '.': parse first (len - 1) chars */
        .long ONEMINUS                         /* c-addr str len-1 */
        .long LIT, 0, DUP, TWOSWAP             /* c-addr 0 0 str len-1 */
        .long QSIGN, TOR, DUP, ZEROEQUAL, QBRANCH, 21f
        .long RFROM, DROP, TWODROP, TWODROP, LIT, 0, EXIT
21:     .long TONUMBER                         /* c-addr ud_lo ud_hi str' rem */
        .long QBRANCH, 3f
        /* Unconverted chars -> fail */
        .long RFROM, DROP, TWODROP, DROP, LIT, 0, EXIT
3:      /* All chars converted -> apply sign */
        .long DROP, ROT, DROP                  /* ud_lo ud_hi */
        .long RFROM, QBRANCH, 4f
        .long DNEGATE
4:      .long LIT, -1, EXIT
2:      .long TWODROP, LIT, 0, EXIT
