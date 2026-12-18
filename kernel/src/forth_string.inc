/* forth_string.inc -- ANS Forth 94 / Forth 2012 STRING (8/8) & STRING-EXT (3/3)
 *
 * Already in forth_m4_prim.inc / forth_m4_high.inc (3 base):
 *   /STRING, CMOVE, CMOVE>
 * Added here (5 base + 3 ext):
 *   Base: -TRAILING, BLANK, COMPARE, SEARCH, SLITERAL
 *   Ext : REPLACES, SUBSTITUTE, UNESCAPE
 */

    .section .bss.str_sub_table, "aw", %nobits
    .balign 4
str_sub_table:
    /* 8 entries x 96 bytes = 768 bytes:
     *   +0:  name_len (1B, 0 = unused, max 30)
     *   +1:  val_len  (1B, max 64)
     *   +2:  name[30]
     *   +32: val[64]
     */
    .space 8 * 96
    .text

/* ===================================================================
 * STRING Base Words (-TRAILING, BLANK, COMPARE, SEARCH, SLITERAL)
 * =================================================================== */

/* -TRAILING ( c-addr u1 -- c-addr u2 ) Strip trailing ASCII spaces */
    head DASHTRAILING, "-TRAILING", docode
        ldr   t1, [psp]         /* c-addr */
1:      cmp   tos, #0
        beq   2f
        subs  t2, tos, #1
        ldrb  w, [t1, t2]
        cmp   w, #32            /* ' ' */
        bne   2f
        mov   tos, t2
        b     1b
2:      next

/* BLANK ( c-addr u -- ) Fill u bytes at c-addr with ASCII spaces */
    head BLANK_WORD, "BLANK", docolon
        .long BL_WORD, FILL, EXIT

/* COMPARE ( c-addr1 u1 c-addr2 u2 -- n ) Unsigned lexicographical compare */
    head COMPARE_WORD, "COMPARE", docode
        ldr   r1, [psp], #4     /* r1 = c-addr2 */
        ldr   r2, [psp], #4     /* r2 = u1 */
        ldr   r3, [psp], #4     /* r3 = c-addr1 */
        cmp   r2, tos
        ite   lo
        movlo r8, r2
        movhs r8, tos           /* r8 = min(u1, u2) */
1:      cmp   r8, #0
        beq   2f
        ldrb  r9, [r3], #1      /* b1 */
        ldrb  r10, [r1], #1     /* b2 */
        cmp   r9, r10
        bne   3f
        subs  r8, r8, #1
        b     1b
2:      cmp   r2, tos
        beq   4f
        blo   5f
        movs  tos, #1
        next
3:      blo   5f
        movs  tos, #1
        next
4:      movs  tos, #0
        next
5:      mvn   tos, #0           /* -1 */
        next

/* SEARCH ( c-addr1 u1 c-addr2 u2 -- c-addr3 u3 flag ) Substring search */
    head SEARCH_WORD, "SEARCH", docode
        ldr   r1, [psp], #4     /* r1 = c-addr2; [psp]=u1, [psp+4]=c-addr1 */
        ldr   r2, [psp]         /* r2 = u1 */
        ldr   r3, [psp, #4]     /* r3 = c-addr1 */
        cmp   tos, #0
        beq   4f                /* empty needle matches immediately */
        cmp   r2, tos
        blo   5f                /* needle longer than haystack */
        subs  r8, r2, tos
        adds  r8, r8, #1        /* r8 = number of candidate positions */
1:      movs  r9, #0
2:      ldrb  r10, [r3, r9]
        ldrb  r11, [r1, r9]
        cmp   r10, r11
        bne   3f
        adds  r9, r9, #1
        cmp   r9, tos
        blo   2b
        /* Match found at r3 with remaining length r2 */
        str   r3, [psp, #4]
        str   r2, [psp]
4:      mvn   tos, #0           /* TRUE */
        next
3:      adds  r3, r3, #1
        subs  r2, r2, #1
        subs  r8, r8, #1
        bne   1b
5:      movs  tos, #0           /* FALSE */
        next

/* SLITERAL ( c-addr1 u -- ) Compile string literal (relocatable via XSQUOTE) */
    immed SLITERAL, "SLITERAL", docolon
        .long LIT, XSQUOTE, COMMAXT
        .long DUP, TOR, HERE_WORD, TOCOUNTED
        .long RFROM, ONEPLUS, ALLOT_WORD, ALIGN_WORD, EXIT

/* ===================================================================
 * Forth 2012 STRING-EXT Words (UNESCAPE, REPLACES, SUBSTITUTE)
 * =================================================================== */

/* UNESCAPE ( c-addr1 u1 c-addr2 -- c-addr2 u2 ) Double every '%' byte */
    head UNESCAPE_WORD, "UNESCAPE", docode
        ldr   r1, [psp], #4     /* r1 = u1; [psp] = c-addr1 */
        ldr   r2, [psp]         /* r2 = c-addr1 */
        str   tos, [psp]        /* output c-addr2 at [psp] */
        mov   r3, tos           /* r3 = dst cursor */
        movs  tos, #0           /* tos = u2 = 0 */
1:      cmp   r1, #0
        beq   2f
        ldrb  r8, [r2], #1
        strb  r8, [r3], #1
        adds  tos, tos, #1
        cmp   r8, #'%'
        bne   3f
        strb  r8, [r3], #1
        adds  tos, tos, #1
3:      subs  r1, r1, #1
        b     1b
2:      next

/* REPLACES ( c-addr1 u1 c-addr2 u2 -- ) Register/update substitution macro */
    head REPLACES_WORD, "REPLACES", docode
        ldr   r1, [psp], #4     /* r1 = c-addr2 (name) */
        ldr   r2, [psp], #4     /* r2 = u1 (val_len) */
        ldr   r3, [psp], #4     /* r3 = c-addr1 (val) */
        mov   r12, tos          /* r12 = u2 (name_len) */
        ldr   tos, [psp], #4    /* finalize new TOS */
        push  {r0, r4-r7, lr}
        cmp   r12, #0
        beq   9f
        cmp   r12, #30
        bhi   9f
        cmp   r2, #64
        it    hi
        movhi r2, #64
        ldr   r4, =str_sub_table
        movs  r5, #8            /* 8 slots */
        movs  r6, #0            /* first empty slot */
1:      ldrb  r7, [r4, #0]      /* entry.name_len */
        cmp   r7, #0
        bne   2f
        cmp   r6, #0
        it    eq
        moveq r6, r4
        b     4f
2:      cmp   r7, r12
        bne   4f
        /* Compare name bytes */
        movs  r8, #0
        adds  r9, r4, #2
3:      ldrb  r10, [r9, r8]
        ldrb  r11, [r1, r8]
        cmp   r10, r11
        bne   4f
        adds  r8, r8, #1
        cmp   r8, r12
        blo   3b
        /* Exact name match -> overwrite this slot */
        mov   r6, r4
        b     5f
4:      adds  r4, r4, #96
        subs  r5, r5, #1
        bne   1b
5:      cmp   r6, #0
        beq   9f                /* table full */
        strb  r12, [r6, #0]     /* name_len */
        strb  r2, [r6, #1]      /* val_len */
        /* Copy name */
        movs  r8, #0
        adds  r9, r6, #2
6:      ldrb  r10, [r1, r8]
        strb  r10, [r9, r8]
        adds  r8, r8, #1
        cmp   r8, r12
        blo   6b
        /* Copy value */
        cmp   r2, #0
        beq   9f
        movs  r8, #0
        adds  r9, r6, #32
7:      ldrb  r10, [r3, r8]
        strb  r10, [r9, r8]
        adds  r8, r8, #1
        cmp   r8, r2
        blo   7b
9:      pop   {r0, r4-r7, lr}
        next

/* SUBSTITUTE ( c-addr1 u1 c-addr2 u2 -- c-addr2 u3 n ) Expand %name% macros */
    head SUBSTITUTE_WORD, "SUBSTITUTE", docode
        ldr   r1, [psp], #4     /* r1 = c-addr2; [psp]=u1, [psp+4]=c-addr1 */
        ldr   r2, [psp]         /* r2 = u1 (src_rem) */
        ldr   r3, [psp, #4]     /* r3 = c-addr1 (src_ptr) */
        str   r1, [psp, #4]     /* output c-addr2 at [psp+4] */
        push  {r4-r7, lr}
        /* r0=dst_cap, r1=dst_base, r2=src_rem, r3=src_ptr, r4=dst_len, r5=subs_cnt */
        movs  r4, #0
        movs  r5, #0
1:      cmp   r2, #0
        beq   9f                /* done */
        ldrb  r6, [r3], #1
        subs  r2, r2, #1
        cmp   r6, #'%'
        bne   8f                /* plain char */
        /* Scan ahead in r3[0..r2-1] for closing '%' */
        movs  r7, #0
2:      cmp   r7, r2
        bhs   8f                /* no closing '%' -> emit literal '%' */
        ldrb  r8, [r3, r7]
        cmp   r8, #'%'
        beq   3f
        adds  r7, r7, #1
        b     2b
3:      /* Found closing '%' at offset r7 */
        cmp   r7, #0
        bne   4f
        /* "%%" -> consume second '%' and emit single '%' */
        adds  r3, r3, #1
        subs  r2, r2, #1
        b     8f
4:      /* Search str_sub_table for name (r3, r7) */
        ldr   r8, =str_sub_table
        movs  r9, #8
5:      ldrb  r10, [r8, #0]
        cmp   r10, r7
        bne   6f
        movs  r11, #0
        adds  r12, r8, #2
51:     ldrb  lr, [r12, r11]
        ldrb  r10, [r3, r11]
        cmp   lr, r10
        bne   6f
        adds  r11, r11, #1
        cmp   r11, r7
        blo   51b
        /* Macro hit! Copy entry.val (len at [r8+1], data at r8+32) */
        ldrb  r9, [r8, #1]
        adds  r10, r8, #32
        movs  r11, #0
52:     cmp   r11, r9
        bhs   53f
        cmp   r4, r0
        bhs   99f               /* overflow */
        ldrb  r12, [r10, r11]
        strb  r12, [r1, r4]
        adds  r4, r4, #1
        adds  r11, r11, #1
        b     52b
53:     adds  r5, r5, #1        /* subs_cnt++ */
        adds  r3, r3, r7
        adds  r3, r3, #1        /* skip name + closing '%' */
        subs  r2, r2, r7
        subs  r2, r2, #1
        b     1b
6:      adds  r8, r8, #96
        subs  r9, r9, #1
        bne   5b
        /* Macro not found -> emit literal '%' + name + '%' */
        cmp   r4, r0
        bhs   99f
        strb  r6, [r1, r4]      /* opening '%' */
        adds  r4, r4, #1
        movs  r11, #0
7:      cmp   r11, r7
        bhs   71f
        cmp   r4, r0
        bhs   99f
        ldrb  r12, [r3, r11]
        strb  r12, [r1, r4]
        adds  r4, r4, #1
        adds  r11, r11, #1
        b     7b
71:     cmp   r4, r0
        bhs   99f
        strb  r6, [r1, r4]      /* closing '%' */
        adds  r4, r4, #1
        adds  r3, r3, r7
        adds  r3, r3, #1
        subs  r2, r2, r7
        subs  r2, r2, #1
        b     1b
8:      /* Emit single byte r6 */
        cmp   r4, r0
        bhs   99f
        strb  r6, [r1, r4]
        adds  r4, r4, #1
        b     1b
99:     /* Overflow -> return n = -1 */
        mvn   r5, #0
9:      mov   r12, r4           /* u3 */
        mov   tos, r5           /* n */
        pop   {r4-r7, lr}
        str   r12, [psp]        /* store u3 */
        next
    .ltorg
