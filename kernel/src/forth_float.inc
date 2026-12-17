/* forth_float.inc -- Hardware FPv4-SP FLOAT (31/31) & Core FLOAT-EXT (17)
 *
 * IEEE-754 binary32 (32-bit single-precision, ~7.22 decimal digits)
 * Dedicated 1 KB Floating-Point Stack: 0x20000400 - 0x200007FF (256 floats)
 *   FSP   = [up, #168] (starts at 0x20000800, full descending)
 *   FPREC = [up, #172] (significant digits for F./FS./FE., default 7)
 *
 * All 3 supported STM32 boards enable SCB->CPACR CP10/CP11 at Reset_Handler.
 */

    .equ F0_TOP, 0x20000800

/* ===================================================================
 * Floating-Point Stack Manipulation Primitives
 * =================================================================== */

/* FDEPTH ( -- +n ) Number of items on floating-point stack */
    head FDEPTH_WORD, "FDEPTH", docode
        str   tos, [psp, #-4]!
        ldr   t1, [up, #168]
        mov32 t2, F0_TOP
        subs  tos, t2, t1
        asrs  tos, tos, #2
        next

/* FDROP ( F: r -- ) */
    head FDROP_WORD, "FDROP", docode
        ldr   t1, [up, #168]
        adds  t1, t1, #4
        str   t1, [up, #168]
        next

/* FDUP ( F: r -- r r ) */
    head FDUP_WORD, "FDUP", docode
        ldr   t1, [up, #168]
        ldr   t2, [t1]
        str   t2, [t1, #-4]!
        str   t1, [up, #168]
        next

/* FSWAP ( F: r1 r2 -- r2 r1 ) */
    head FSWAP_WORD, "FSWAP", docode
        ldr   t1, [up, #168]
        ldr   t2, [t1]          /* r2 */
        ldr   r8, [t1, #4]      /* r1 */
        str   r8, [t1]
        str   t2, [t1, #4]
        next

/* FOVER ( F: r1 r2 -- r1 r2 r1 ) */
    head FOVER_WORD, "FOVER", docode
        ldr   t1, [up, #168]
        ldr   t2, [t1, #4]      /* r1 */
        str   t2, [t1, #-4]!
        str   t1, [up, #168]
        next

/* FROT ( F: r1 r2 r3 -- r2 r3 r1 ) */
    head FROT_WORD, "FROT", docode
        ldr   t1, [up, #168]
        ldr   t2, [t1]          /* r3 */
        ldr   r8, [t1, #4]      /* r2 */
        ldr   r9, [t1, #8]      /* r1 */
        str   r9, [t1]          /* top = r1 */
        str   t2, [t1, #4]      /* nos = r3 */
        str   r8, [t1, #8]      /* 3rd = r2 */
        next

/* (FLIT) ( F: -- r ) Push inline 32-bit IEEE-754 float literal onto F: */
    head XFLIT, "(FLIT)", docode
        ldr   t2, [f_ip], #4
        ldr   t1, [up, #168]
        str   t2, [t1, #-4]!
        str   t1, [up, #168]
        next

/* F>BITS ( -- u ) ( F: r -- ) Pop float as raw 32-bit IEEE-754 word */
    head FTOBITS, "F>BITS", docode
        str   tos, [psp, #-4]!
        ldr   t1, [up, #168]
        ldr   tos, [t1], #4
        str   t1, [up, #168]
        next

/* BITS>F ( u -- ) ( F: -- r ) Push raw 32-bit IEEE-754 word onto F: */
    head BITSTOF, "BITS>F", docode
        ldr   t1, [up, #168]
        str   tos, [t1, #-4]!
        str   t1, [up, #168]
        ldr   tos, [psp], #4
        next

/* ===================================================================
 * Memory & Alignment Primitives (F@, F!, SF@, SF!, FLOATS, FLOAT+, etc.)
 * =================================================================== */

/* F@ ( f-addr -- ) ( F: -- r ) */
    head FFETCH, "F@", docode
        ldr   t2, [tos]
        ldr   t1, [up, #168]
        str   t2, [t1, #-4]!
        str   t1, [up, #168]
        ldr   tos, [psp], #4
        next

/* F! ( f-addr -- ) ( F: r -- ) */
    head FSTORE, "F!", docode
        ldr   t1, [up, #168]
        ldr   t2, [t1], #4
        str   t1, [up, #168]
        str   t2, [tos]
        ldr   tos, [psp], #4
        next

/* SF@ ( sf-addr -- ) ( F: -- r ) */
    head SFFETCH, "SF@", docolon
        .long FFETCH, EXIT

/* SF! ( sf-addr -- ) ( F: r -- ) */
    head SFSTORE, "SF!", docolon
        .long FSTORE, EXIT

/* FALIGN / SFALIGN ( -- ) */
    head FALIGN_WORD, "FALIGN", docolon
        .long ALIGN_WORD, EXIT
    head SFALIGN_WORD, "SFALIGN", docolon
        .long ALIGN_WORD, EXIT

/* FALIGNED / SFALIGNED ( addr -- f-addr ) */
    head FALIGNED_WORD, "FALIGNED", docolon
        .long ALIGNED_WORD, EXIT
    head SFALIGNED_WORD, "SFALIGNED", docolon
        .long ALIGNED_WORD, EXIT

/* FLOAT+ / SFLOAT+ ( f-addr1 -- f-addr2 ) */
    head FLOATPLUS, "FLOAT+", docolon
        .long CELLPLUS, EXIT
    head SFLOATPLUS, "SFLOAT+", docolon
        .long CELLPLUS, EXIT

/* FLOATS / SFLOATS ( n1 -- n2 ) */
    head FLOATS_WORD, "FLOATS", docolon
        .long CELLS_WORD, EXIT
    head SFLOATS_WORD, "SFLOATS", docolon
        .long CELLS_WORD, EXIT

/* FLITERAL ( F: r -- ) Compile float literal when STATE != 0 */
    immed FLITERAL_WORD, "FLITERAL", docolon
        .long STATE_WORD, FETCH, QBRANCH, 1f
        .long LIT, XFLIT, COMMAXT
        .long FTOBITS, COMMA_WORD
1:      .long EXIT

/* FVARIABLE ( "<spaces>name" -- ) */
    head FVARIABLE_WORD, "FVARIABLE", docolon
        .long CREATE, LIT, 4, ALLOT_WORD, EXIT

/* FCONSTANT ( "<spaces>name" -- ) ( F: r -- ) */
    head FCONSTANT_WORD, "FCONSTANT", docolon
        .long CREATE, STORCOLON
        .long LIT, XFLIT, COMMAXT
        .long FTOBITS, COMMA_WORD
        .long CEXIT, EXIT

/* ===================================================================
 * Hardware VFPv4-SP Arithmetic, Rounding & Comparison Primitives
 * =================================================================== */

/* F+ ( F: r1 r2 -- r1+r2 ) */
    head FPLUS, "F+", docode
        ldr      t1, [up, #168]
        vldr.f32 s1, [t1]
        vldr.f32 s0, [t1, #4]
        vadd.f32 s0, s0, s1
        adds     t1, t1, #4
        vstr.f32 s0, [t1]
        str      t1, [up, #168]
        next

/* F- ( F: r1 r2 -- r1-r2 ) */
    head FMINUS, "F-", docode
        ldr      t1, [up, #168]
        vldr.f32 s1, [t1]
        vldr.f32 s0, [t1, #4]
        vsub.f32 s0, s0, s1
        adds     t1, t1, #4
        vstr.f32 s0, [t1]
        str      t1, [up, #168]
        next

/* F* ( F: r1 r2 -- r1*r2 ) */
    head FSTAR, "F*", docode
        ldr      t1, [up, #168]
        vldr.f32 s1, [t1]
        vldr.f32 s0, [t1, #4]
        vmul.f32 s0, s0, s1
        adds     t1, t1, #4
        vstr.f32 s0, [t1]
        str      t1, [up, #168]
        next

/* F/ ( F: r1 r2 -- r1/r2 ) */
    head FSLASH, "F/", docode
        ldr      t1, [up, #168]
        vldr.f32 s1, [t1]
        vldr.f32 s0, [t1, #4]
        vdiv.f32 s0, s0, s1
        adds     t1, t1, #4
        vstr.f32 s0, [t1]
        str      t1, [up, #168]
        next

/* FNEGATE ( F: r -- -r ) */
    head FNEGATE_WORD, "FNEGATE", docode
        ldr      t1, [up, #168]
        vldr.f32 s0, [t1]
        vneg.f32 s0, s0
        vstr.f32 s0, [t1]
        next

/* FABS ( F: r -- |r| ) */
    head FABS_WORD, "FABS", docode
        ldr      t1, [up, #168]
        vldr.f32 s0, [t1]
        vabs.f32 s0, s0
        vstr.f32 s0, [t1]
        next

/* FSQRT ( F: r -- sqrt(r) ) */
    head FSQRT_WORD, "FSQRT", docode
        ldr      t1, [up, #168]
        vldr.f32 s0, [t1]
        vsqrt.f32 s0, s0
        vstr.f32 s0, [t1]
        next

/* FMIN ( F: r1 r2 -- min(r1,r2) ) */
    head FMIN_WORD, "FMIN", docode
        ldr      t1, [up, #168]
        vldr.f32 s1, [t1]
        vldr.f32 s0, [t1, #4]
        vcmp.f32 s0, s1
        vmrs     APSR_nzcv, FPSCR
        it       gt
        vmovgt.f32 s0, s1
        adds     t1, t1, #4
        vstr.f32 s0, [t1]
        str      t1, [up, #168]
        next

/* FMAX ( F: r1 r2 -- max(r1,r2) ) */
    head FMAX_WORD, "FMAX", docode
        ldr      t1, [up, #168]
        vldr.f32 s1, [t1]
        vldr.f32 s0, [t1, #4]
        vcmp.f32 s0, s1
        vmrs     APSR_nzcv, FPSCR
        it       lt
        vmovlt.f32 s0, s1
        adds     t1, t1, #4
        vstr.f32 s0, [t1]
        str      t1, [up, #168]
        next

/* F0= ( -- flag ) ( F: r -- ) */
    head FZEROEQ, "F0=", docode
        str      tos, [psp, #-4]!
        ldr      t1, [up, #168]
        vldr.f32 s0, [t1]
        adds     t1, t1, #4
        str      t1, [up, #168]
        vcmp.f32 s0, #0.0
        vmrs     APSR_nzcv, FPSCR
        ite      eq
        mvneq    tos, #0
        movne    tos, #0
        next

/* F0< ( -- flag ) ( F: r -- ) */
    head FZEROLESS, "F0<", docode
        str      tos, [psp, #-4]!
        ldr      t1, [up, #168]
        vldr.f32 s0, [t1]
        adds     t1, t1, #4
        str      t1, [up, #168]
        vcmp.f32 s0, #0.0
        vmrs     APSR_nzcv, FPSCR
        ite      mi
        mvnmi    tos, #0
        movpl    tos, #0
        next

/* F< ( -- flag ) ( F: r1 r2 -- ) */
    head FLESS, "F<", docode
        str      tos, [psp, #-4]!
        ldr      t1, [up, #168]
        vldr.f32 s1, [t1]       /* r2 */
        vldr.f32 s0, [t1, #4]   /* r1 */
        adds     t1, t1, #8
        str      t1, [up, #168]
        vcmp.f32 s0, s1
        vmrs     APSR_nzcv, FPSCR
        ite      mi
        mvnmi    tos, #0
        movpl    tos, #0
        next

/* FTRUNC ( F: r -- trunc(r) ) Round toward zero */
    head FTRUNC_WORD, "FTRUNC", docode
        ldr      t1, [up, #168]
        ldr      t2, [t1]
        ubfx     r8, t2, #23, #8
        cmp      r8, #150       /* |r| >= 2^23 or NaN/Inf: already integral */
        bhs      1f
        vmov     s0, t2
        vcvt.s32.f32 s1, s0     /* round toward zero */
        vcvt.f32.s32 s0, s1
        vstr.f32 s0, [t1]
1:      next

/* FROUND ( F: r -- round(r) ) Round to nearest-even */
    head FROUND_WORD, "FROUND", docode
        ldr      t1, [up, #168]
        ldr      t2, [t1]
        ubfx     r8, t2, #23, #8
        cmp      r8, #150
        bhs      1f
        vmov     s0, t2
        vcvtr.s32.f32 s1, s0    /* round to nearest-even (FPSCR default) */
        vcvt.f32.s32 s0, s1
        vstr.f32 s0, [t1]
1:      next

/* FLOOR ( F: r -- floor(r) ) Round toward -infinity */
    head FLOOR_WORD, "FLOOR", docode
        ldr      t1, [up, #168]
        ldr      t2, [t1]
        ubfx     r8, t2, #23, #8
        cmp      r8, #150
        bhs      1f
        vmov     s0, t2
        vcvt.s32.f32 s1, s0     /* trunc(r) */
        vcvt.f32.s32 s1, s1
        vcmp.f32 s1, s0         /* if trunc(r) > r, subtract 1.0 */
        vmrs     APSR_nzcv, FPSCR
        ble      2f
        vmov.f32 s2, #1.0
        vsub.f32 s1, s1, s2
2:      vstr.f32 s1, [t1]
1:      next

/* ===================================================================
 * Integer <-> Float Conversions (S>F, F>S, D>F, F>D)
 * =================================================================== */

/* S>F ( n -- ) ( F: -- r ) */
    head STOF, "S>F", docode
        vmov     s0, tos
        vcvt.f32.s32 s0, s0
        ldr      t1, [up, #168]
        sub      t1, t1, #4
        vstr.f32 s0, [t1]
        str      t1, [up, #168]
        ldr      tos, [psp], #4
        next

/* F>S ( -- n ) ( F: r -- ) */
    head FTOS, "F>S", docode
        str      tos, [psp, #-4]!
        ldr      t1, [up, #168]
        vldr.f32 s0, [t1]
        adds     t1, t1, #4
        str      t1, [up, #168]
        vcvt.s32.f32 s0, s0
        vmov     tos, s0
        next

/* D>F ( d_lo d_hi -- ) ( F: -- r ) */
    head DTOF, "D>F", docode
        ldr      t2, [psp], #4  /* t2 = d_lo, tos = d_hi */
        mov      r8, tos        /* save sign in r8 */
        cmp      tos, #0
        bge      1f
        /* 64-bit negate (tos:t2) */
        rsbs     t2, t2, #0
        mvns     tos, tos
        adc      tos, tos, #0
1:      vmov     s0, tos
        vcvt.f32.u32 s0, s0     /* float(hi) */
        mov32    r9, 0x4F800000 /* 2^32 as binary32 */
        vmov     s2, r9
        vmul.f32 s0, s0, s2     /* hi * 2^32 */
        vmov     s1, t2
        vcvt.f32.u32 s1, s1     /* float(lo) */
        vadd.f32 s0, s0, s1
        cmp      r8, #0
        it       lt
        vneglt.f32 s0, s0
        ldr      t1, [up, #168]
        sub      t1, t1, #4
        vstr.f32 s0, [t1]
        str      t1, [up, #168]
        ldr      tos, [psp], #4
        next

/* F>D ( -- d_lo d_hi ) ( F: r -- ) */
    head FTOD, "F>D", docode
        str      tos, [psp, #-4]!
        ldr      t1, [up, #168]
        ldr      t2, [t1], #4   /* t2 = raw IEEE-754 bits */
        str      t1, [up, #168]

        mov      r8, t2         /* r8 bit 31 = sign */
        ubfx     r9, t2, #23, #8
        subs     r9, r9, #127   /* r9 = unbiased exponent e */
        blt      .Lftod_zero    /* |r| < 1.0 -> 0 0 */

        ubfx     r10, t2, #0, #23
        orr      r10, r10, #0x00800000  /* 24-bit significand m */

        cmp      r9, #23
        bgt      .Lftod_shl
        /* 0 <= e <= 23: lo = m >> (23 - e), hi = 0 */
        rsb      r11, r9, #23
        lsr      t2, r10, r11
        movs     tos, #0
        b        .Lftod_sign

.Lftod_shl:
        subs     r11, r9, #23   /* shift = e - 23 (1..39) */
        cmp      r11, #32
        bge      .Lftod_hi_only
        /* 1 <= shift <= 31 */
        lsl      t2, r10, r11   /* lo = m << shift */
        rsb      r9, r11, #32
        lsr      tos, r10, r9   /* hi = m >> (32 - shift) */
        b        .Lftod_sign

.Lftod_hi_only:
        subs     r11, r11, #32  /* shift - 32 */
        movs     t2, #0
        lsl      tos, r10, r11
        b        .Lftod_sign

.Lftod_zero:
        movs     t2, #0
        movs     tos, #0
        b        .Lftod_done

.Lftod_sign:
        cmp      r8, #0
        bge      .Lftod_done
        rsbs     t2, t2, #0
        mvns     tos, tos
        adc      tos, tos, #0

.Lftod_done:
        str      t2, [psp, #-4]! /* push d_lo; tos = d_hi */
        next

/* ===================================================================
 * Binary Power-of-10 Table for >FLOAT and REPRESENT
 * =================================================================== */
    .balign 4
f_pow10_tbl:
    .long 0x41200000    /* 1e1  */
    .long 0x42C80000    /* 1e2  */
    .long 0x461C4000    /* 1e4  */
    .long 0x4CBEBC20    /* 1e8  */
    .long 0x5A0E1BCA    /* 1e16 */
    .long 0x749DC5AE    /* 1e32 */

/* f_scale10 ( s0 = val, r0 = signed exp10 -- s0 = val * 10^exp10 )
 * Clobbers: r0, r1, r2, s1
 */
    .thumb_func
f_scale10:
    cmp      r0, #0
    beq      .Lsc_done
    movs     r1, #0             /* r1 = neg_exp flag */
    bgt      1f
    movs     r1, #1
    rsbs     r0, r0, #0         /* r0 = |exp10| */
1:  /* Clamp huge exponents cleanly to Inf / 0.0 */
    cmp      r0, #38
    ble      2f
    cmp      r1, #0
    bne      .Lsc_underflow
    mov32    r2, 0x7F800000     /* +Inf */
    vmov     s0, r2
    bx       lr
.Lsc_underflow:
    movs     r2, #0
    vmov     s0, r2             /* 0.0 */
    bx       lr
2:  mov32    r2, f_pow10_tbl
3:  cmp      r0, #0
    beq      .Lsc_done
    tst      r0, #1
    beq      4f
    vldr.f32 s1, [r2]
    cmp      r1, #0
    ite      eq
    vmuleq.f32 s0, s0, s1
    vdivne.f32 s0, s0, s1
4:  adds     r2, r2, #4
    lsrs     r0, r0, #1
    b        3b
.Lsc_done:
    bx       lr

/* ===================================================================
 * >FLOAT ( c-addr u -- true | false ) ( F: -- r | )
 * ANS Forth / Forth 2012 compliant floating-point string parser.
 * =================================================================== */
    head TOFLOAT, ">FLOAT", docode
        /* [psp] = c-addr, tos = u */
        ldr      r2, [psp], #4  /* r2 = ptr */
        mov      r3, tos        /* r3 = rem len */
        push     {r4-r6, lr}    /* preserve f_ip=r4, psp=r5, rsp=r6; up=r7 untouched */

        /* Skip leading spaces */
1:      cmp      r3, #0
        beq      .Ltf_blank
        ldrb     r4, [r2]
        cmp      r4, #32
        bne      2f
        adds     r2, r2, #1
        subs     r3, r3, #1
        b        1b

.Ltf_blank:
        /* Blank string -> 0.0E TRUE per ANS Forth 12.6.1.0558 */
        movs     r4, #0
        ldr      r5, [up, #168]
        str      r4, [r5, #-4]!
        str      r5, [up, #168]
        mvn      tos, #0
        pop      {r4-r6, lr}
        next

2:      /* Trim trailing spaces */
        add      r4, r2, r3
        subs     r4, r4, #1
        ldrb     r5, [r4]
        cmp      r5, #32
        bne      3f
        subs     r3, r3, #1
        b        2b

3:      /* Optional leading sign */
        movs     r4, #0         /* r4 = sign (0=pos, 1=neg) */
        ldrb     r5, [r2]
        cmp      r5, #'-'
        bne      4f
        movs     r4, #1
        adds     r2, r2, #1
        subs     r3, r3, #1
        b        5f
4:      cmp      r5, #'+'
        bne      5f
        adds     r2, r2, #1
        subs     r3, r3, #1

5:      /* Parse mantissa digits + optional '.'
         * r5  = uint32 mantissa (up to 9 digits for exact binary32 precision)
         * r6  = exp10 adjustment
         * r12 = flags: bit 0 = saw_digit, bit 1 = saw_dot, bits[15:8] = digit_count
         */
        movs     r5, #0
        movs     r6, #0
        mov      r12, #0

.Ltf_mloop:
        cmp      r3, #0
        beq      .Ltf_done_parse
        ldrb     r8, [r2]
        cmp      r8, #'0'
        blo      .Ltf_not_dig
        cmp      r8, #'9'
        bhi      .Ltf_not_dig
        orr      r12, r12, #1   /* saw_digit = 1 */
        subs     r8, r8, #'0'
        ubfx     r9, r12, #8, #8 /* digit count */
        cmp      r9, #9
        bhs      .Ltf_extra_dig
        /* mant = mant * 10 + digit */
        movs     r10, #10
        mla      r5, r5, r10, r8
        adds     r9, r9, #1
        bfi      r12, r9, #8, #8
        tst      r12, #2        /* after decimal point? */
        it       ne
        subne    r6, r6, #1
        b        .Ltf_next_m
.Ltf_extra_dig:
        tst      r12, #2        /* before decimal point? */
        it       eq
        addeq    r6, r6, #1
.Ltf_next_m:
        adds     r2, r2, #1
        subs     r3, r3, #1
        b        .Ltf_mloop

.Ltf_not_dig:
        cmp      r8, #'.'
        bne      .Ltf_chk_exp
        tst      r12, #2        /* second dot -> invalid */
        bne      .Ltf_fail
        orr      r12, r12, #2
        adds     r2, r2, #1
        subs     r3, r3, #1
        b        .Ltf_mloop

.Ltf_chk_exp:
        tst      r12, #1        /* must have seen at least 1 digit */
        beq      .Ltf_fail
        /* Accept E, e, D, d, or signed exponent +/- */
        cmp      r8, #'E'
        beq      .Ltf_eat_e
        cmp      r8, #'e'
        beq      .Ltf_eat_e
        cmp      r8, #'D'
        beq      .Ltf_eat_e
        cmp      r8, #'d'
        beq      .Ltf_eat_e
        cmp      r8, #'+'
        beq      .Ltf_exp_sign
        cmp      r8, #'-'
        beq      .Ltf_exp_sign
        b        .Ltf_fail

.Ltf_eat_e:
        adds     r2, r2, #1
        subs     r3, r3, #1
        cmp      r3, #0
        beq      .Ltf_done_parse /* ANS Forth allows trailing 'E' with no digits = E0 */

.Ltf_exp_sign:
        movs     r9, #0         /* r9 = exp_neg */
        ldrb     r8, [r2]
        cmp      r8, #'-'
        bne      6f
        movs     r9, #1
        adds     r2, r2, #1
        subs     r3, r3, #1
        b        7f
6:      cmp      r8, #'+'
        bne      7f
        adds     r2, r2, #1
        subs     r3, r3, #1

7:      movs     r10, #0        /* r10 = parsed exponent */
.Ltf_eloop:
        cmp      r3, #0
        beq      8f
        ldrb     r8, [r2]
        cmp      r8, #'0'
        blo      .Ltf_fail
        cmp      r8, #'9'
        bhi      .Ltf_fail
        subs     r8, r8, #'0'
        movs     r11, #10
        mla      r10, r10, r11, r8
        adds     r2, r2, #1
        subs     r3, r3, #1
        b        .Ltf_eloop
8:      cmp      r9, #0
        ite      eq
        addeq    r6, r6, r10
        subne    r6, r6, r10

.Ltf_done_parse:
        tst      r12, #1
        beq      .Ltf_fail
        /* Convert uint32 mantissa r5 -> s0 and scale by 10^r6 */
        vmov     s0, r5
        vcvt.f32.u32 s0, s0
        cmp      r5, #0
        beq      9f
        mov      r0, r6
        bl       f_scale10
9:      cmp      r4, #0
        it       ne
        vnegne.f32 s0, s0
        ldr      r5, [up, #168]
        sub      r5, r5, #4
        vstr.f32 s0, [r5]
        str      r5, [up, #168]
        mvn      tos, #0        /* TRUE */
        pop      {r4-r6, lr}
        next

.Ltf_fail:
        movs     tos, #0        /* FALSE */
        pop      {r4-r6, lr}
        next

/* FLOAT-LIT? ( c-addr u -- flag ) ( F: -- r | )
 * Used by INTERPRET: requires 'E' or 'e' in token, then calls >FLOAT.
 */
    head FLOAT_LIT_Q, "FLOAT-LIT?", docolon
        .long TWODUP, LIT, 'E', SCAN, NIP
        .long TOR, TWODUP, LIT, 'e', SCAN, NIP, RFROM, ORR_WORD
        .long QBRANCH, 1f
        .long TOFLOAT, EXIT
1:      .long TWODROP, FALSE_WORD, EXIT

/* ===================================================================
 * REPRESENT ( c-addr u -- n flag1 flag2 ) ( F: r -- )
 * Extracts u rounded decimal digits into c-addr, decimal exponent n
 * (for 0.d1d2... * 10^n), sign flag1, and finite flag2.
 * =================================================================== */
    head REPRESENT_WORD, "REPRESENT", docode
        /* [psp] = c-addr, tos = u */
        ldr      r2, [psp], #4  /* r2 = c-addr */
        mov      r3, tos        /* r3 = u */
        push     {r4-r7, lr}

        /* Pop float from F: */
        ldr      r4, [up, #168]
        ldr      r5, [r4], #4   /* r5 = raw IEEE-754 bits */
        str      r4, [up, #168]

        /* r4 = flag1 (sign: -1 if neg, 0 if pos) */
        movs     r4, #0
        tst      r5, #0x80000000
        it       ne
        mvnne    r4, #0

        /* Clear sign bit -> |r| */
        bic      r5, r5, #0x80000000

        /* Check NaN / Inf (exp == 0xFF) */
        ubfx     r6, r5, #23, #8
        cmp      r6, #0xFF
        bne      .Lrep_finite
        /* Non-finite: fill c-addr with 'I' or 'N' and return n=0, flag1, flag2=0 */
        movs     r7, #'I'
        ubfx     r6, r5, #0, #23
        cmp      r6, #0
        it       ne
        movne    r7, #'N'
        movs     r6, #0
1:      cmp      r6, r3
        bhs      2f
        strb     r7, [r2, r6]
        adds     r6, r6, #1
        b        1b
2:      movs     r6, #0         /* n = 0 */
        movs     tos, #0        /* flag2 = FALSE */
        b        .Lrep_ret

.Lrep_finite:
        /* Check zero */
        cmp      r5, #0
        bne      .Lrep_nonzero
        movs     r7, #'0'
        movs     r6, #0
3:      cmp      r6, r3
        bhs      4f
        strb     r7, [r2, r6]
        adds     r6, r6, #1
        b        3b
4:      movs     r6, #0         /* n = 0 (ANS Forth: 0.0 -> n=0 or 1, digits "000...") */
        mvn      tos, #0        /* flag2 = TRUE */
        b        .Lrep_ret

.Lrep_nonzero:
        /* Normalize s0 = |r| into [1.0, 10.0), tracking base-10 exponent r6 */
        vmov     s0, r5
        movs     r6, #0         /* r6 = e (so ANS n = e + 1) */
        vmov.f32 s2, #10.0
        vmov.f32 s3, #1.0

        /* Scale down if >= 10.0 using binary powers of 10 (32,16,8,4,2,1) */
        mov32    r7, f_pow10_tbl
        adds     r7, r7, #20    /* point to 1e32 */
        movs     r8, #32
.Lrep_dn:
        vldr.f32 s1, [r7]
        vcmp.f32 s0, s1
        vmrs     APSR_nzcv, FPSCR
        blo      5f
        vdiv.f32 s0, s0, s1
        adds     r6, r6, r8
5:      subs     r7, r7, #4
        lsrs     r8, r8, #1
        bne      .Lrep_dn

        /* Scale up if < 1.0 using binary powers of 10 */
        vcmp.f32 s0, s3
        vmrs     APSR_nzcv, FPSCR
        bhs      .Lrep_digits
        mov32    r7, f_pow10_tbl
        adds     r7, r7, #20
        movs     r8, #32
.Lrep_up:
        vldr.f32 s1, [r7]
        vmul.f32 s4, s0, s1
        vcmp.f32 s4, s2         /* s0 * 10^k < 10.0? */
        vmrs     APSR_nzcv, FPSCR
        bhs      6f
        vmov.f32 s0, s4
        subs     r6, r6, r8
6:      subs     r7, r7, #4
        lsrs     r8, r8, #1
        bne      .Lrep_up
        /* Final safety step if still < 1.0 */
        vcmp.f32 s0, s3
        vmrs     APSR_nzcv, FPSCR
        bhs      .Lrep_digits
        vmul.f32 s0, s0, s2
        subs     r6, r6, #1

.Lrep_digits:
        /* Emit u digits into c-addr[0..u-1] */
        movs     r7, #0
7:      cmp      r7, r3
        bhs      .Lrep_round
        vcvt.s32.f32 s1, s0     /* digit = trunc(s0) */
        vmov     r8, s1
        cmp      r8, #9
        it       gt
        movgt    r8, #9
        cmp      r8, #0
        it       lt
        movlt    r8, #0
        vmov     s1, r8
        vcvt.f32.s32 s1, s1
        vsub.f32 s0, s0, s1
        vmul.f32 s0, s0, s2     /* s0 = (s0 - d) * 10.0 */
        adds     r8, r8, #'0'
        strb     r8, [r2, r7]
        adds     r7, r7, #1
        b        7b

.Lrep_round:
        /* Round up if next digit >= 5.0 */
        vmov.f32 s1, #5.0
        vcmp.f32 s0, s1
        vmrs     APSR_nzcv, FPSCR
        blo      .Lrep_ok
        mov      r7, r3
.Lrep_carry:
        cmp      r7, #0
        beq      .Lrep_overflow
        subs     r7, r7, #1
        ldrb     r8, [r2, r7]
        adds     r8, r8, #1
        cmp      r8, #'9'
        ble      8f
        movs     r8, #'0'
        strb     r8, [r2, r7]
        b        .Lrep_carry
8:      strb     r8, [r2, r7]
        b        .Lrep_ok

.Lrep_overflow:
        /* Carry rippled past digit 0 -> '1', increment exponent */
        cmp      r3, #0
        beq      .Lrep_ok
        movs     r8, #'1'
        strb     r8, [r2, #0]
        adds     r6, r6, #1

.Lrep_ok:
        adds     r6, r6, #1     /* ANS Forth exponent n = e + 1 */
        mvn      tos, #0        /* flag2 = TRUE */

.Lrep_ret:
        /* Restore Forth VM registers FIRST (psp=r5!), then push n (r6) and flag1 (r4) */
        mov      r10, r6        /* n */
        mov      r11, r4        /* flag1 */
        pop      {r4-r7, lr}
        str      r10, [psp, #-4]!
        str      r11, [psp, #-4]!
        next

/* ===================================================================
 * High-Level FLOAT-EXT: PRECISION, SET-PRECISION, F., FS., FE., F~
 * =================================================================== */

/* PRECISION ( -- u ) */
    head PRECISION_WORD, "PRECISION", docolon
        .long FPREC_WORD, FETCH, EXIT

/* SET-PRECISION ( u -- ) Clamp to 1..16 */
    head SET_PREC_WORD, "SET-PRECISION", docolon
        .long LIT, 1, MAX_WORD, LIT, 16, MIN_WORD, FPREC_WORD, STORE, EXIT

/* (.FEXP) ( exp -- ) Print E<signed-exp> with trailing space */
    head DOT_FEXP, "(.FEXP)", docolon
        .long LIT, 'E', EMIT, DOT, EXIT

/* FS. ( F: r -- ) Print r in scientific notation [-]d.ddddddE<exp> */
    head FSDOT_WORD, "FS.", docolon
        .long PAD_WORD, PRECISION_WORD, REPRESENT_WORD
        .long ZEROEQUAL, QBRANCH, 1f
        /* Non-finite */
        .long QBRANCH, 11f, LIT, '-', EMIT
11:     .long DROP, PAD_WORD, LIT, 3, TYPE, SPACE_WORD, EXIT
1:      /* stack: n flag1 */
        .long QBRANCH, 2f, LIT, '-', EMIT
2:      /* Print first digit, '.', remaining digits, E<n-1> */
        .long PAD_WORD, CFETCH, EMIT
        .long LIT, '.', EMIT
        .long PRECISION_WORD, ONEMINUS, DUP, ZEROGREATER, QBRANCH, 3f
        .long PAD_WORD, CHARPLUS, SWOP, TYPE, BRANCH, 4f
3:      .long DROP
4:      .long DUP, QBRANCH, 5f, ONEMINUS
5:      .long DOT_FEXP, EXIT

/* F. ( F: r -- ) Print r in fixed-point (or scientific if very large/small) */
    head FDOT_WORD, "F.", docolon
        .long PAD_WORD, PRECISION_WORD, REPRESENT_WORD
        .long ZEROEQUAL, QBRANCH, 1f
        .long QBRANCH, 11f, LIT, '-', EMIT
11:     .long DROP, PAD_WORD, LIT, 3, TYPE, SPACE_WORD, EXIT
1:      /* stack: n flag1 */
        .long QBRANCH, 2f, LIT, '-', EMIT
2:      /* Check if 0 <= n <= PRECISION: print fixed-point */
        .long DUP, LIT, 0, PRECISION_WORD, ONEPLUS, WITHIN, QBRANCH, 6f
        /* n == 0 -> print "0." + all digits */
        .long DUP, QBRANCH, 3f
        /* Print first n digits, '.', remaining (PRECISION - n) digits */
        .long PAD_WORD, OVERR, TYPE
        .long LIT, '.', EMIT
        .long PRECISION_WORD, OVERR, MINUS, DUP, ZEROGREATER, QBRANCH, 21f
        .long PAD_WORD, ROT, PLUS, SWOP, TYPE, SPACE_WORD, EXIT
21:     .long TWODROP, LIT, '0', EMIT, SPACE_WORD, EXIT
3:      .long DROP, LIT, '0', EMIT, LIT, '.', EMIT
        .long PAD_WORD, PRECISION_WORD, TYPE, SPACE_WORD, EXIT
6:      /* Out of fixed range -> scientific format from PAD */
        .long PAD_WORD, CFETCH, EMIT, LIT, '.', EMIT
        .long PRECISION_WORD, ONEMINUS, DUP, ZEROGREATER, QBRANCH, 7f
        .long PAD_WORD, CHARPLUS, SWOP, TYPE, BRANCH, 8f
7:      .long DROP
8:      .long ONEMINUS, DOT_FEXP, EXIT

/* FE. ( F: r -- ) Print r in engineering notation (exponent multiple of 3) */
    head FEDOT_WORD, "FE.", docolon
        .long PAD_WORD, PRECISION_WORD, REPRESENT_WORD
        .long ZEROEQUAL, QBRANCH, 1f
        .long QBRANCH, 11f, LIT, '-', EMIT
11:     .long DROP, PAD_WORD, LIT, 3, TYPE, SPACE_WORD, EXIT
1:      .long QBRANCH, 2f, LIT, '-', EMIT
2:      /* Compute eng_exp = floor((n-1)/3)*3 and lead_digits = n - eng_exp (1..3) */
        .long DUP, QBRANCH, 5f
        .long ONEMINUS, STOD, LIT, 3, FMSLASHMOD /* rem quot */
        .long LIT, 3, STAR, TOR                  /* R: eng_exp; stack: rem (0..2) */
        .long ONEPLUS                            /* lead = 1..3 */
        .long PAD_WORD, OVERR, TYPE
        .long LIT, '.', EMIT
        .long PRECISION_WORD, OVERR, MINUS, DUP, ZEROGREATER, QBRANCH, 3f
        .long PAD_WORD, ROT, PLUS, SWOP, TYPE, BRANCH, 4f
3:      .long TWODROP
4:      .long RFROM, DOT_FEXP, EXIT
5:      /* Zero: 0.000...E0 */
        .long DROP, LIT, '0', EMIT, LIT, '.', EMIT
        .long PAD_WORD, PRECISION_WORD, ONEMINUS, LIT, 1, MAX_WORD, TYPE
        .long LIT, 0, DOT_FEXP, EXIT

/* F~ ( -- flag ) ( F: r1 r2 r3 -- ) Approximate floating-point equality */
    head FPROXIMATE, "F~", docolon
        .long FDUP_WORD, FZEROEQ, QBRANCH, 1f
        /* r3 == 0: exact bitwise comparison */
        .long FDROP_WORD, FTOBITS, FTOBITS, EQUAL, EXIT
1:      .long FDUP_WORD, FZEROLESS, QBRANCH, 2f
        /* r3 < 0: |r1 - r2| < |r3| * (|r1| + |r2|) */
        .long FABS_WORD
        /* F: r1 r2 |r3| -> compute |r1|+|r2| and |r1-r2| */
        .long FROT_WORD, FROT_WORD      /* F: |r3| r1 r2 */
        .long FOVER_WORD, FOVER_WORD    /* F: |r3| r1 r2 r1 r2 */
        .long FMINUS, FABS_WORD         /* F: |r3| r1 r2 |r1-r2| */
        .long FROT_WORD, FABS_WORD      /* F: |r3| r2 |r1-r2| |r1| */
        .long FROT_WORD, FABS_WORD      /* F: |r3| |r1-r2| |r1| |r2| */
        .long FPLUS                     /* F: |r3| |r1-r2| (|r1|+|r2|) */
        .long FROT_WORD, FSTAR          /* F: |r1-r2| (|r1|+|r2|)*|r3| */
        .long FLESS, EXIT
2:      /* r3 > 0: |r1 - r2| < r3 */
        .long FROT_WORD, FROT_WORD      /* F: r3 r1 r2 */
        .long FMINUS, FABS_WORD         /* F: r3 |r1-r2| */
        .long FSWAP_WORD, FLESS, EXIT
