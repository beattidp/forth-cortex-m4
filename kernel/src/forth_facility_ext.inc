/* forth_facility_ext.inc -- Forth 2012 FACILITY-EXT Word Set (37/37 = 100%)
 *
 * Structures (5):  BEGIN-STRUCTURE, END-STRUCTURE, +FIELD, FIELD:, CFIELD:
 * Timing/IO (3):   MS, EMIT?, TIME&DATE
 * Keyboard (29):   EKEY, EKEY?, EKEY>CHAR, EKEY>FKEY,
 *                  K-ALT-MASK, K-CTRL-MASK, K-SHIFT-MASK,
 *                  K-DELETE, K-DOWN, K-END, K-HOME, K-INSERT, K-LEFT,
 *                  K-NEXT, K-PRIOR, K-RIGHT, K-UP, K-F1 .. K-F12
 */

#if defined(STM32G474xx)
    .equ CYCLES_PER_MS, 170000
    .equ CYCLES_PER_S,  170000000
#else
    .equ CYCLES_PER_MS, 168000
    .equ CYCLES_PER_S,  168000000
#endif

    .equ DEMCR_ADDR,    0xE000EDFC
    .equ DWT_CTRL,      0xE0001000
    .equ DWT_CYCCNT,    0xE0001004

    .section .bss.fac_clock, "aw", %nobits
    .balign 4
fac_clk_inited:
    .space 4
fac_last_cyc:
    .space 4
fac_subsec_cyc:
    .space 4
fac_uptime_sec:
    .space 4
    .text

/* Helper: ensure DWT->CYCCNT is enabled (clobbers r1, r2) */
fac_dwt_enable:
        mov32 r1, DEMCR_ADDR
        ldr   r2, [r1]
        orr   r2, r2, #(1 << 24)        /* TRCENA */
        str   r2, [r1]
        mov32 r1, DWT_CTRL
        ldr   r2, [r1]
        orr   r2, r2, #1                /* CYCCNTENA */
        str   r2, [r1]
        bx    lr

/* ===================================================================
 * Timing & Output Ready (MS, EMIT?, TIME&DATE)
 * =================================================================== */

/* EMIT? ( -- flag ) Console UART is always available for output */
    head EMITQ, "EMIT?", docolon
        .long TRUE_WORD, EXIT

/* MS ( u -- ) Accurate millisecond delay using Cortex-M4 DWT->CYCCNT */
    head MS_WORD, "MS", docode
        push  {r4, lr}
        bl    fac_dwt_enable
        mov   r4, tos                   /* r4 = ms remaining */
        mov32 r1, DWT_CYCCNT
        mov32 r2, CYCLES_PER_MS
1:      cmp   r4, #0
        beq   3f
        ldr   r3, [r1]                  /* start cycle */
2:      ldr   r8, [r1]
        subs  r8, r8, r3
        cmp   r8, r2
        blo   2b
        subs  r4, r4, #1
        b     1b
3:      pop   {r4, lr}
        ldr   tos, [psp], #4
        next

/* TIME&DATE ( -- +n1 +n2 +n3 +n4 +n5 +n6 ) sec min hr day month year (2026-01-01 + uptime) */
    head TIME_DATE, "TIME&DATE", docode
        str   tos, [psp, #-4]!          /* save old TOS */
        push  {r4-r7, lr}
        bl    fac_dwt_enable
        mov32 r1, DWT_CYCCNT
        ldr   r2, [r1]                  /* now_cyc */
        ldr   r4, =fac_clk_inited
        ldr   r0, [r4, #0]
        cmp   r0, #0
        bne   1f
        movs  r0, #1
        str   r0, [r4, #0]
        str   r2, [r4, #4]              /* last_cyc = now */
        movs  r0, #0
        str   r0, [r4, #8]              /* subsec_cyc = 0 */
        str   r0, [r4, #12]             /* uptime_sec = 0 */
        b     2f
1:      ldr   r3, [r4, #4]              /* last_cyc */
        subs  r3, r2, r3                /* delta_cyc */
        str   r2, [r4, #4]
        ldr   r5, [r4, #8]              /* subsec_cyc */
        adds  r5, r5, r3
        mov32 r6, CYCLES_PER_S
        ldr   r7, [r4, #12]             /* uptime_sec */
11:     cmp   r5, r6
        blo   12f
        subs  r5, r5, r6
        adds  r7, r7, #1
        b     11b
12:     str   r5, [r4, #8]
        str   r7, [r4, #12]
2:      ldr   r0, [r4, #12]             /* total seconds */
        movs  r1, #60
        udiv  r2, r0, r1
        mls   r3, r2, r1, r0            /* r3 = sec (0..59) */
        udiv  r4, r2, r1
        mls   r5, r4, r1, r2            /* r5 = min (0..59) */
        movs  r1, #24
        udiv  r6, r4, r1
        mls   r7, r6, r1, r4            /* r7 = hr (0..23) */
        adds  r6, r6, #1                /* day (1..) */
        movs  r0, r3                    /* sec */
        movs  r1, r5                    /* min */
        movs  r2, r7                    /* hr */
        movs  r3, r6                    /* day */
        pop   {r4-r7, lr}
        /* Push sec, min, hr, day, month(1), year(2026) */
        str   r0, [psp, #-4]!           /* sec */
        str   r1, [psp, #-4]!           /* min */
        str   r2, [psp, #-4]!           /* hr */
        str   r3, [psp, #-4]!           /* day */
        movs  r0, #1
        str   r0, [psp, #-4]!           /* month = 1 */
        movw  tos, #2026                /* year = 2026 */
        next

    .ltorg

/* ===================================================================
 * Structures (BEGIN-STRUCTURE, END-STRUCTURE, +FIELD, FIELD:, CFIELD:)
 * =================================================================== */

/* BEGIN-STRUCTURE ( "<spaces>name" -- struct-sys 0 ) */
    head BEGIN_STRUCT, "BEGIN-STRUCTURE", docolon
        .long CREATE, HERE_WORD, LIT, 0, COMMA_WORD
        .long LIT, docon, LASTNFA_WORD, FETCH, NFATOCFA, STORECF
        .long LIT, 0, EXIT

/* END-STRUCTURE ( struct-sys +n -- ) */
    head END_STRUCT, "END-STRUCTURE", docolon
        .long SWOP, STORE, EXIT

/* +FIELD ( n1 n2 "<spaces>name" -- n3 ) */
    head PLUS_FIELD, "+FIELD", docolon
        .long CREATE, STORCOLON
        .long OVERR, QDUP, QBRANCH, 1f
        .long LIT, LIT, COMMAXT, COMMA_WORD
        .long LIT, PLUS, COMMAXT
1:      .long CEXIT, PLUS, EXIT

/* FIELD: ( n1 "<spaces>name" -- n2 ) Cell-aligned 4-byte field */
    head FIELD_COLON, "FIELD:", docolon
        .long ALIGNED_WORD, LIT, 4, PLUS_FIELD, EXIT

/* CFIELD: ( n1 "<spaces>name" -- n2 ) 1-byte character field */
    head CFIELD_COLON, "CFIELD:", docolon
        .long LIT, 1, PLUS_FIELD, EXIT

/* ===================================================================
 * Extended Keyboard Constants & Events (29 words)
 * =================================================================== */

    head K_SHIFT_MASK, "K-SHIFT-MASK", docon
        .long 0x00000100
    head K_CTRL_MASK,  "K-CTRL-MASK",  docon
        .long 0x00000200
    head K_ALT_MASK,   "K-ALT-MASK",   docon
        .long 0x00000400

    head K_UP,     "K-UP",     docon
        .long 0x80000001
    head K_DOWN,   "K-DOWN",   docon
        .long 0x80000002
    head K_RIGHT,  "K-RIGHT",  docon
        .long 0x80000003
    head K_LEFT,   "K-LEFT",   docon
        .long 0x80000004
    head K_HOME,   "K-HOME",   docon
        .long 0x80000005
    head K_END,    "K-END",    docon
        .long 0x80000006
    head K_PRIOR,  "K-PRIOR",  docon
        .long 0x80000007
    head K_NEXT,   "K-NEXT",   docon
        .long 0x80000008
    head K_INSERT, "K-INSERT", docon
        .long 0x80000009
    head K_DELETE, "K-DELETE", docon
        .long 0x8000000A

    head K_F1,  "K-F1",  docon
        .long 0x80000011
    head K_F2,  "K-F2",  docon
        .long 0x80000012
    head K_F3,  "K-F3",  docon
        .long 0x80000013
    head K_F4,  "K-F4",  docon
        .long 0x80000014
    head K_F5,  "K-F5",  docon
        .long 0x80000015
    head K_F6,  "K-F6",  docon
        .long 0x80000016
    head K_F7,  "K-F7",  docon
        .long 0x80000017
    head K_F8,  "K-F8",  docon
        .long 0x80000018
    head K_F9,  "K-F9",  docon
        .long 0x80000019
    head K_F10, "K-F10", docon
        .long 0x8000001A
    head K_F11, "K-F11", docon
        .long 0x8000001B
    head K_F12, "K-F12", docon
        .long 0x8000001C

/* EKEY? ( -- flag ) True if keyboard event byte is available */
    head EKEYQ, "EKEY?", docolon
        .long QUERYKEY, EXIT

/* EKEY>CHAR ( u -- u false | char true ) */
    head EKEYTOCHAR, "EKEY>CHAR", docolon
        .long DUP, LIT, 256, ULESS, QBRANCH, 1f
        .long TRUE_WORD, EXIT
1:      .long FALSE_WORD, EXIT

/* EKEY>FKEY ( u1 -- u2 flag ) */
    head EKEYTOFKEY, "EKEY>FKEY", docolon
        .long DUP, LIT, 0x80000000, ANDD, ZEROEQUAL, ZEROEQUAL, EXIT

/* EKEY ( -- u ) Read keyboard event, decoding VT100 CSI sequences */
    head EKEY_WORD, "EKEY", docolon
        .long KEY
        .long DUP, LIT, 27, EQUAL, QBRANCH, 9f
        /* Poll KEY? up to 5000 iterations (~2 ms) so we catch '[' immediately without UART overrun */
        .long LIT, 5000
0:      .long QUERYKEY, QBRANCH, 01f
        .long DROP, BRANCH, 02f
01:     .long ONEMINUS, DUP, ZEROEQUAL, QBRANCH, 0b
        .long DROP, BRANCH, 9f
02:     .long KEY, DUP, LIT, '[', EQUAL, QBRANCH, 8f
        .long TWODROP, KEY
        .long DUP, LIT, 'A', EQUAL, QBRANCH, 1f, DROP, K_UP, EXIT
1:      .long DUP, LIT, 'B', EQUAL, QBRANCH, 2f, DROP, K_DOWN, EXIT
2:      .long DUP, LIT, 'C', EQUAL, QBRANCH, 3f, DROP, K_RIGHT, EXIT
3:      .long DUP, LIT, 'D', EQUAL, QBRANCH, 4f, DROP, K_LEFT, EXIT
4:      .long DUP, LIT, 'H', EQUAL, QBRANCH, 5f, DROP, K_HOME, EXIT
5:      .long DUP, LIT, 'F', EQUAL, QBRANCH, 6f, DROP, K_END, EXIT
6:      .long DUP, LIT, '2', EQUAL, QBRANCH, 61f, DROP, KEY, DROP, K_INSERT, EXIT
61:     .long DUP, LIT, '3', EQUAL, QBRANCH, 62f, DROP, KEY, DROP, K_DELETE, EXIT
62:     .long DUP, LIT, '5', EQUAL, QBRANCH, 63f, DROP, KEY, DROP, K_PRIOR, EXIT
63:     .long DUP, LIT, '6', EQUAL, QBRANCH, 9f,  DROP, KEY, DROP, K_NEXT, EXIT
8:      .long DROP
9:      .long EXIT
