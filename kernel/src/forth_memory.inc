/* forth_memory.inc -- ANS Forth 94 / Forth 2012 MEMORY Word Set (3/3 = 100%)
 *
 * Words: ALLOCATE, FREE, RESIZE
 * Heap : 16 KB dedicated region at 0x20012000 .. 0x20015FBF (16,320 bytes)
 *
 * Block Header (8 bytes, 4-byte aligned):
 *   +0: size_flags  (total block bytes including 8-byte header; bit 0 = 1 if used, 0 if free; 0 = sentinel)
 *   +4: magic       (0x48454150 = "HEAP")
 *   +8: payload     (returned a-addr)
 */

    .equ HEAP_START, 0x20012000
    .equ HEAP_SIZE,  0x3FB8             /* 16312 bytes + 8-byte sentinel = 0x3FC0 */
    .equ HEAP_END,   0x20015FB8         /* sentinel header address */
    .equ HEAP_MAGIC, 0x48454150

    .section .bss.heap_state, "aw", %nobits
    .balign 4
heap_inited:
    .space 4
    .text

/* Internal helper: ensure heap is initialized (clobbers r1, r2, r3) */
heap_ensure_init:
        ldr   r1, =heap_inited
        ldr   r2, [r1]
        cmp   r2, #0
        bne   1f
        movs  r2, #1
        str   r2, [r1]
        mov32 r1, HEAP_START
        mov32 r2, HEAP_SIZE
        mov32 r3, HEAP_MAGIC
        str   r2, [r1, #0]              /* single free block */
        str   r3, [r1, #4]
        mov32 r1, HEAP_END
        movs  r2, #0                    /* sentinel size = 0 */
        str   r2, [r1, #0]
        str   r3, [r1, #4]
1:      bx    lr

/* Internal helper: coalesce all adjacent free blocks (clobbers r1-r3, r8-r10) */
heap_coalesce:
        mov32 r1, HEAP_START
1:      ldr   r2, [r1, #0]              /* size_flags */
        cmp   r2, #0
        beq   9f                        /* reached sentinel */
        tst   r2, #1
        bne   2f                        /* allocated -> advance */
        /* Current block is free: check next block */
        adds  r3, r1, r2                /* next header */
        ldr   r8, [r3, #0]
        cmp   r8, #0
        beq   9f                        /* next is sentinel */
        tst   r8, #1
        bne   2f                        /* next is allocated -> advance */
        /* Both current and next are free -> merge */
        adds  r2, r2, r8
        str   r2, [r1, #0]
        movs  r9, #0
        str   r9, [r3, #4]              /* clear merged header magic */
        b     1b                        /* re-check merged block against its new next */
2:      bic   r2, r2, #1
        adds  r1, r1, r2
        b     1b
9:      bx    lr

/* Internal C-callable allocator: r0 = requested bytes -> r0 = a-addr (or 0 on fail)
 * Clobbers r1-r3, r8-r11, lr. Preserves r4-r7.
 */
heap_alloc_raw:
        push  {lr}
        mov   r11, r0                   /* save requested bytes */
        bl    heap_ensure_init
        /* need = ALIGN4(req) + 8, minimum 16 bytes */
        adds  r0, r11, #3
        bic   r0, r0, #3
        adds  r0, r0, #8
        cmp   r0, #16
        it    lo
        movlo r0, #16                   /* r0 = need */
        mov32 r1, HEAP_START
        mov32 r10, HEAP_MAGIC
1:      ldr   r2, [r1, #0]
        cmp   r2, #0
        beq   8f                        /* OOM */
        tst   r2, #1
        bne   2f                        /* used */
        cmp   r2, r0
        blo   2f                        /* too small */
        /* Found free block of size r2 >= r0 */
        subs  r3, r2, r0                /* remainder */
        cmp   r3, #16
        blo   3f                        /* don't split */
        /* Split: allocated [r1, r0|1], free [r1+r0, r3] */
        orr   r8, r0, #1
        str   r8, [r1, #0]
        adds  r9, r1, r0
        str   r3, [r9, #0]
        str   r10, [r9, #4]
        adds  r0, r1, #8                /* return payload ptr */
        pop   {pc}
3:      /* Use entire block */
        orr   r8, r2, #1
        str   r8, [r1, #0]
        adds  r0, r1, #8
        pop   {pc}
2:      bic   r2, r2, #1
        adds  r1, r1, r2
        b     1b
8:      movs  r0, #0
        pop   {pc}

/* ALLOCATE ( u -- a-addr ior ) Allocate u bytes from dynamic heap */
    head ALLOCATE_WORD, "ALLOCATE", docode
        push  {lr}
        bl    heap_alloc_raw
        pop   {lr}
        cmp   r0, #0
        beq   1f
        str   r0, [psp, #-4]!           /* push a-addr */
        movs  tos, #0                   /* ior = 0 */
        next
1:      movs  r1, #0
        str   r1, [psp, #-4]!           /* a-addr = 0 */
        mvn   tos, #58                  /* ior = -59 (ALLOCATE failed) */
        next

/* FREE ( a-addr -- ior ) Free heap block and coalesce adjacent free blocks */
    head FREE_WORD, "FREE", docode
        push  {lr}
        mov   r11, tos
        bl    heap_ensure_init
        /* Validate a-addr within [HEAP_START+8, HEAP_END) and aligned */
        mov32 r1, HEAP_START + 8
        cmp   r11, r1
        blo   8f
        mov32 r1, HEAP_END
        cmp   r11, r1
        bhs   8f
        tst   r11, #3
        bne   8f
        subs  r1, r11, #8               /* header ptr */
        ldr   r2, [r1, #4]              /* magic */
        mov32 r3, HEAP_MAGIC
        cmp   r2, r3
        bne   8f
        ldr   r2, [r1, #0]              /* size_flags */
        tst   r2, #1
        beq   8f                        /* double free! */
        bic   r2, r2, #1                /* mark free */
        str   r2, [r1, #0]
        bl    heap_coalesce
        pop   {lr}
        movs  tos, #0                   /* ior = 0 */
        next
8:      pop   {lr}
        mvn   tos, #59                  /* ior = -60 (FREE failed) */
        next

/* RESIZE ( a-addr1 u -- a-addr2 ior ) Resize existing heap allocation */
    head RESIZE_WORD, "RESIZE", docode
        ldr   r1, [psp]                 /* r1 = a-addr1 (keep slot for a-addr2) */
        push  {r4, r5, lr}
        mov   r4, r1                    /* r4 = a-addr1 */
        mov   r5, tos                   /* r5 = requested u */
        bl    heap_ensure_init
        /* Validate a-addr1 */
        mov32 r1, HEAP_START + 8
        cmp   r4, r1
        blo   8f
        mov32 r1, HEAP_END
        cmp   r4, r1
        bhs   8f
        tst   r4, #3
        bne   8f
        subs  r1, r4, #8                /* header ptr */
        ldr   r2, [r1, #4]
        mov32 r3, HEAP_MAGIC
        cmp   r2, r3
        bne   8f
        ldr   r2, [r1, #0]
        tst   r2, #1
        beq   8f                        /* not allocated */
        bic   r2, r2, #1                /* r2 = current total block size */
        /* Compute needed total block size: need = ALIGN4(u) + 8 (min 16) */
        adds  r3, r5, #3
        bic   r3, r3, #3
        adds  r3, r3, #8
        cmp   r3, #16
        it    lo
        movlo r3, #16                   /* r3 = need */
        cmp   r3, r2
        bhi   2f                        /* need > current -> grow */
        /* Shrink or same size: split if r2 - r3 >= 16 */
        subs  r8, r2, r3
        cmp   r8, #16
        blo   1f
        orr   r9, r3, #1
        str   r9, [r1, #0]
        adds  r9, r1, r3
        str   r8, [r9, #0]
        mov32 r10, HEAP_MAGIC
        str   r10, [r9, #4]
        bl    heap_coalesce
1:      pop   {r4, r5, lr}
        movs  tos, #0                   /* [psp] still has a-addr1, ior = 0 */
        next
2:      /* Grow: check if next block is free and combined size >= need */
        adds  r8, r1, r2                /* next header */
        ldr   r9, [r8, #0]
        cmp   r9, #0
        beq   3f                        /* sentinel */
        tst   r9, #1
        bne   3f                        /* next is used */
        adds  r10, r2, r9               /* combined size */
        cmp   r10, r3
        blo   3f                        /* still too small */
        /* Expand in-place! */
        movs  r11, #0
        str   r11, [r8, #4]             /* clear old next magic */
        subs  r11, r10, r3
        cmp   r11, #16
        blo   21f
        orr   r12, r3, #1
        str   r12, [r1, #0]
        adds  r12, r1, r3
        str   r11, [r12, #0]
        mov32 r8, HEAP_MAGIC
        str   r8, [r12, #4]
        b     1b
21:     orr   r12, r10, #1
        str   r12, [r1, #0]
        b     1b
3:      /* Allocate new block, copy old payload (r2 - 8 bytes), free old */
        mov   r0, r5
        bl    heap_alloc_raw
        cmp   r0, #0
        beq   8f                        /* OOM -> keep a-addr1 intact, return -61 */
        /* Copy (r2 - 8) bytes from r4 to r0 */
        subs  r1, r4, #8
        ldr   r2, [r1, #0]
        bic   r2, r2, #1
        subs  r2, r2, #8                /* old payload bytes */
        movs  r3, #0
4:      cmp   r3, r2
        bhs   5f
        ldrb  r8, [r4, r3]
        strb  r8, [r0, r3]
        adds  r3, r3, #1
        b     4b
5:      /* Free old block and coalesce */
        subs  r1, r4, #8
        ldr   r2, [r1, #0]
        bic   r2, r2, #1
        str   r2, [r1, #0]
        mov   r4, r0                    /* save new a-addr2 in r4 */
        bl    heap_coalesce
        mov   r0, r4
        pop   {r4, r5, lr}
        str   r0, [psp]                 /* a-addr2 */
        movs  tos, #0                   /* ior = 0 */
        next
8:      pop   {r4, r5, lr}
        mvn   tos, #60                  /* ior = -61 (RESIZE failed); [psp] unchanged */
        next
    .ltorg
