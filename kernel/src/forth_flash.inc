/* forth_flash.inc -- Persistent Flash Extended Dictionary for CamelForth Cortex-M4
 *
 * Targets: ST Nucleo-G474RE (STM32G474RET6) & Olimex STM32-E407 (STM32F407ZGT6)
 *
 * Flash Extended Dictionary Region: 0x08010000 - 0x0801FFFF (64 KB)
 *   - STM32G474RE: Bank 1 Pages 32..63 (DBANK=1, 2 KB) or Pages 16..31 (DBANK=0, 4 KB)
 *   - STM32F407ZG: Sector 4 (64 KB)
 *
 * Metadata Header at 0x08010000 (24 bytes = 3 x 64-bit double-words):
 *   +0x00 : MAGIC      = 0x464F5254 ("FORT")
 *   +0x04 : KERNEL_END = [ROM_LATEST] (invalidates stale Flash dict on kernel rebuild)
 *   +0x08 : EXT_LATEST = NFA of last word in Flash extended dictionary
 *   +0x0C : EXT_END    = 8-byte-aligned end address of Flash extended dictionary
 *   +0x10 : EXT_VDP    = Next free SRAM address in Flashed Variable Area (0x20018000+)
 *   +0x14 : RESERVED   = 0
 *
 * Forth Words:
 *   FLASH-SAVE  ( -- ) Relocate RAM words into Flash (appending to existing Flash dict)
 *   FLASH-RESET ( -- ) Erase Flash extended dictionary and restore ROM dictionary end
 *   FLASH-INFO  ( -- ) Print Flash extended dictionary usage and VDP status
 */

    .equ FLASH_DICT_BASE,   0x08010000
    .equ FLASH_DICT_SIZE,   0x00010000
    .equ FLASH_MAGIC,       0x464F5254
    .equ FLASH_HDR_SIZE,    24
    .equ RAM_DICT_BASE,     0x20002000
    .equ RELOC_TAB_BASE,    0x20017000
    .equ RELOC_MAX_WORDS,   256
    .equ VAR_RAM_BASE,      0x20018000
    .equ VAR_RAM_END,       0x2001E000

/* ===================================================================
 * Thumb-2 BL Decode / Encode & Relocation Lookup Helpers
 * ===================================================================
 */

/* flash_decode_bl ( cfa_addr [R0] -- target_addr [R0] )
 * Decodes a 32-bit Thumb-2 BL instruction at cfa_addr and returns its target address (even).
 */
    .thumb_func
flash_decode_bl:
    ldrh  r1, [r0]              /* hw1 */
    ldrh  r2, [r0, #2]          /* hw2 */
    ubfx  r3, r1, #10, #1       /* S */
    ubfx  r12, r2, #13, #1      /* J1 */
    eor   r12, r12, r3
    eor   r12, r12, #1          /* I1 = ~(J1 ^ S) */
    push  {r4}
    ubfx  r4, r2, #11, #1       /* J2 */
    eor   r4, r4, r3
    eor   r4, r4, #1            /* I2 = ~(J2 ^ S) */
    ubfx  r1, r1, #0, #10       /* imm10 */
    ubfx  r2, r2, #0, #11       /* imm11 */
    /* Assemble 25-bit signed offset: S:I1:I2:imm10:imm11:0 */
    lsls  r3, r3, #24
    orr   r3, r3, r12, lsl #23
    orr   r3, r3, r4, lsl #22
    orr   r3, r3, r1, lsl #12
    orr   r3, r3, r2, lsl #1
    /* Sign-extend from bit 24 */
    lsls  r3, r3, #7
    asrs  r3, r3, #7
    adds  r0, r0, #4
    adds  r0, r0, r3
    pop   {r4}
    bx    lr

/* flash_encode_bl ( dst_buf [R0], flash_cfa [R1], target [R2] -- void )
 * Encodes a 32-bit Thumb-2 BL from flash_cfa to target and writes 4 bytes at dst_buf.
 */
    .thumb_func
flash_encode_bl:
    push  {r4-r6}
    bic   r2, r2, #1            /* clear Thumb bit on target */
    adds  r3, r1, #4            /* PC = flash_cfa + 4 */
    subs  r3, r2, r3            /* byte offset */
    asrs  r3, r3, #1            /* halfword offset */

    ubfx  r4, r3, #23, #1       /* S */
    ubfx  r5, r3, #22, #1       /* I1 */
    ubfx  r6, r3, #21, #1       /* I2 */
    eor   r5, r5, r4
    eor   r5, r5, #1            /* J1 = ~(I1 ^ S) */
    eor   r6, r6, r4
    eor   r6, r6, #1            /* J2 = ~(I2 ^ S) */

    ubfx  r1, r3, #11, #10      /* imm10 */
    orr   r1, r1, r4, lsl #10   /* S << 10 */
    orr   r1, r1, #0xF000       /* hw1 */

    ubfx  r2, r3, #0, #11       /* imm11 */
    orr   r2, r2, r5, lsl #13   /* J1 << 13 */
    orr   r2, r2, r6, lsl #11   /* J2 << 11 */
    orr   r2, r2, #0xD000       /* hw2 */

    strh  r1, [r0]
    strh  r2, [r0, #2]
    pop   {r4-r6}
    bx    lr

/* flash_lookup_ram_cfa ( ram_cfa_even [R0], tab [R1], count [R2] -- flash_cfa_even [R0] or 0 ) */
    .thumb_func
flash_lookup_ram_cfa:
    movs  r3, #0
1:  cmp   r3, r2
    bge   2f
    ldr   r12, [r1, #4]         /* tab[i].ram_cfa */
    cmp   r12, r0
    beq   3f
    adds  r1, r1, #16
    adds  r3, r3, #1
    b     1b
2:  movs  r0, #0
    bx    lr
3:  ldr   r0, [r1, #12]         /* tab[i].flash_cfa */
    bx    lr

/* flash_lookup_ram_nfa ( ram_nfa [R0], tab [R1], count [R2] -- flash_nfa [R0] or 0 ) */
    .thumb_func
flash_lookup_ram_nfa:
    movs  r3, #0
1:  cmp   r3, r2
    bge   2f
    ldr   r12, [r1, #0]         /* tab[i].ram_lfa */
    adds  r12, r12, #5          /* ram_nfa = ram_lfa + 5 */
    cmp   r12, r0
    beq   3f
    adds  r1, r1, #16
    adds  r3, r3, #1
    b     1b
2:  movs  r0, #0
    bx    lr
3:  ldr   r0, [r1, #8]          /* tab[i].flash_nfa */
    bx    lr

/* ===================================================================
 * forth_flash_save_impl ( up [R0] -- status [R0] )
 *
 * Returns:
 *   0 = Success
 *   1 = Nothing to save (RAM dictionary empty)
 *   2 = Flash dictionary full or SRAM staging overflow
 *   3 = Too many words in single save (> 256)
 *   4 = Writable variable SRAM area full (> 24 KB)
 *   0x100 | sr = Flash erase hardware error
 *   0x200 | sr = Flash program hardware error
 * ===================================================================
 */
    .thumb_func
forth_flash_save_impl:
    push  {r4-r11, lr}
    sub   sp, sp, #32
    /* Local stack slots:
     *   [sp, #0]  = up
     *   [sp, #4]  = ram_here (4-byte aligned)
     *   [sp, #8]  = word_count (N)
     *   [sp, #12] = existing_len (bytes in Flash, >= 24)
     *   [sp, #16] = base_vdp
     *   [sp, #20] = final_flash_end (8-byte aligned)
     *   [sp, #24] = new_vdp
     *   [sp, #28] = staging_base
     */
    str   r0, [sp, #0]

    /* 1. Check RAM_HERE > RAM_DICT_BASE */
    ldr   r1, [r0, #16]         /* DP */
    adds  r1, r1, #3
    bics  r1, r1, #3            /* ram_here = ALIGN4(DP) */
    str   r1, [sp, #4]
    mov32 r2, RAM_DICT_BASE
    cmp   r1, r2
    bhi   1f
    movs  r0, #1                /* Nothing to save */
    b     .Lsave_exit

1:  /* 2. Walk dictionary from LATEST backwards to collect all RAM words */
    ldr   r4, [r0, #28]         /* r4 = cur_nfa = LATEST */
    mov32 r5, RELOC_TAB_BASE    /* r5 = tab ptr */
    movs  r6, #0                /* r6 = N */
    mov32 r7, RAM_DICT_BASE
    ldr   r8, [sp, #4]          /* r8 = ram_here */

.Lwalk_ram:
    cmp   r4, r7
    blo   .Lwalk_done
    cmp   r4, r8
    bhs   .Lwalk_done

    cmp   r6, #RELOC_MAX_WORDS
    blo   2f
    movs  r0, #3                /* Too many words */
    b     .Lsave_exit
2:
    subs  r9, r4, #5            /* r9 = ram_lfa = nfa - 5 */
    /* Compute ram_cfa = ALIGN4(nfa + 1 + (ldrb[nfa] & 0x7F)) */
    ldrb  r10, [r4]
    and   r10, r10, #0x7F
    adds  r10, r4, r10
    adds  r10, r10, #4          /* +1 (count byte) + 3 (align) */
    bics  r10, r10, #3          /* r10 = ram_cfa (even) */

    str   r9,  [r5, #0]         /* tab[N].ram_lfa */
    str   r10, [r5, #4]         /* tab[N].ram_cfa */
    adds  r5, r5, #16
    adds  r6, r6, #1

    ldr   r4, [r9]              /* follow LFA -> prev NFA */
    b     .Lwalk_ram

.Lwalk_done:
    cmp   r6, #0
    bne   3f
    movs  r0, #1                /* No RAM words found */
    b     .Lsave_exit
3:
    str   r6, [sp, #8]          /* save N */

    /* Reverse tab[0 .. N-1] in-place so index 0 is oldest (lowest RAM addr) */
    mov32 r1, RELOC_TAB_BASE
    subs  r2, r6, #1
    lsls  r2, r2, #4
    adds  r2, r1, r2            /* r2 = &tab[N-1] */
.Lrev_loop:
    cmp   r1, r2
    bhs   .Lrev_done
    ldr   r3, [r1, #0]
    ldr   r4, [r1, #4]
    ldr   r5, [r2, #0]
    ldr   r7, [r2, #4]
    str   r5, [r1, #0]
    str   r7, [r1, #4]
    str   r3, [r2, #0]
    str   r4, [r2, #4]
    adds  r1, r1, #16
    subs  r2, r2, #16
    b     .Lrev_loop
.Lrev_done:

    /* 3. Inspect existing Flash header at FLASH_DICT_BASE */
    mov32 r4, FLASH_DICT_BASE
    ldr   r1, [r4, #0]          /* MAGIC */
    mov32 r2, FLASH_MAGIC
    cmp   r1, r2
    bne   .Lflash_empty
    ldr   r1, [r4, #4]          /* KERNEL_END */
    mov32 r2, ROM_LATEST
    ldr   r2, [r2]
    cmp   r1, r2
    bne   .Lflash_empty

    /* Valid existing Flash extended dictionary */
    ldr   r1, [r4, #12]         /* EXT_END */
    subs  r1, r1, r4            /* existing_len = EXT_END - FLASH_DICT_BASE */
    str   r1, [sp, #12]
    ldr   r2, [r4, #16]         /* EXT_VDP */
    str   r2, [sp, #16]
    b     .Lpass1_start

.Lflash_empty:
    movs  r1, #FLASH_HDR_SIZE
    str   r1, [sp, #12]
    mov32 r2, VAR_RAM_BASE
    str   r2, [sp, #16]

.Lpass1_start:
    /* 4. Pass 1: Measure each word and assign Flash NFA/CFA & VDP slots */
    mov32 r4, FLASH_DICT_BASE
    ldr   r1, [sp, #12]         /* existing_len */
    adds  r4, r4, r1            /* r4 = cur_flash */
    ldr   r5, [sp, #16]         /* r5 = cur_vdp */
    mov32 r6, RELOC_TAB_BASE    /* r6 = &tab[i] */
    movs  r7, #0                /* r7 = i */
    ldr   r8, [sp, #8]          /* r8 = N */

.Lp1_loop:
    cmp   r7, r8
    bge   .Lp1_done

    ldr   r9,  [r6, #0]         /* ram_lfa */
    ldr   r10, [r6, #4]         /* ram_cfa */
    /* ram_end = (i + 1 < N) ? tab[i+1].ram_lfa : ram_here */
    adds  r1, r7, #1
    cmp   r1, r8
    bge   4f
    ldr   r11, [r6, #16]        /* tab[i+1].ram_lfa */
    b     5f
4:  ldr   r11, [sp, #4]         /* ram_here */
5:
    subs  r1, r10, r9           /* r1 = hdr_len = ram_cfa - ram_lfa */
    adds  r2, r4, #5            /* flash_nfa = cur_flash + 5 */
    adds  r3, r4, r1            /* flash_cfa = cur_flash + hdr_len */
    str   r2, [r6, #8]          /* tab[i].flash_nfa */
    str   r3, [r6, #12]         /* tab[i].flash_cfa */

    /* Decode RAM BL at ram_cfa to check if dovar (0x20001010) */
    mov   r0, r10
    bl    flash_decode_bl       /* r0 = ram_target */
    mov32 r1, 0x20001010        /* ram_dovar */
    cmp   r0, r1
    bne   .Lp1_normal

    /* Writable variable / CREATE buffer: allocate from VDP, Flash PFA = 4 bytes */
    adds  r2, r10, #4           /* ram_pfa */
    subs  r2, r11, r2           /* ram_pfa_len */
    cmp   r2, #0
    bgt   6f
    movs  r2, #4                /* minimum 4 bytes */
6:  adds  r2, r2, #3
    bics  r2, r2, #3            /* ALIGN4(ram_pfa_len) */
    adds  r5, r5, r2            /* cur_vdp += aligned_len */
    mov32 r1, VAR_RAM_END
    cmp   r5, r1
    bls   7f
    movs  r0, #4                /* VDP variable RAM full */
    b     .Lsave_exit
7:  ldr   r3, [r6, #12]         /* flash_cfa */
    adds  r4, r3, #8            /* cur_flash = flash_cfa + 4 (CFA) + 4 (ptr) */
    b     .Lp1_next

.Lp1_normal:
    adds  r2, r10, #4           /* ram_pfa */
    subs  r2, r11, r2           /* pfa_len = ram_end - ram_pfa */
    ldr   r3, [r6, #12]         /* flash_cfa */
    adds  r4, r3, #4            /* flash_pfa */
    adds  r4, r4, r2
    adds  r4, r4, #3
    bics  r4, r4, #3            /* cur_flash = ALIGN4(flash_pfa + pfa_len) */

.Lp1_next:
    adds  r6, r6, #16
    adds  r7, r7, #1
    b     .Lp1_loop

.Lp1_done:
    /* Align final_flash_end to 8 bytes for STM32G474 double-word ECC */
    adds  r4, r4, #7
    bics  r4, r4, #7
    str   r4, [sp, #20]         /* final_flash_end */
    str   r5, [sp, #24]         /* new_vdp */

    /* Check total_len <= FLASH_DICT_SIZE (64 KB) */
    mov32 r1, FLASH_DICT_BASE
    subs  r2, r4, r1            /* r2 = total_len */
    mov32 r3, FLASH_DICT_SIZE
    cmp   r2, r3
    bls   8f
    movs  r0, #2                /* Flash full */
    b     .Lsave_exit
8:
#if ENABLE_BLOCK
    /* Check staging buffer fits between ALIGN8(ram_here) and 0x20015FC0 (Block Cache) */
    mov32 r0, 0x20015FC0
#else
    /* Check staging buffer fits between ALIGN8(ram_here) and RELOC_TAB_BASE (84 KB) */
    mov32 r0, RELOC_TAB_BASE
#endif
    ldr   r1, [sp, #4]          /* ram_here */
    adds  r1, r1, #7
    bics  r1, r1, #7            /* staging_base */
    str   r1, [sp, #28]
    adds  r3, r1, r2            /* staging_end = staging_base + total_len */
    cmp   r3, r0
    bls   9f
    movs  r0, #2                /* Staging overflow */
    b     .Lsave_exit
9:
    /* 5. Pass 2: Build complete staged Flash image in SRAM */
    ldr   r4, [sp, #28]         /* r4 = staging_base */
    ldr   r2, [sp, #12]         /* existing_len */
    cmp   r2, #FLASH_HDR_SIZE
    bls   .Lwrite_hdr

    /* Copy existing Flash dictionary bytes [FLASH_DICT_BASE .. +existing_len) to staging */
    mov32 r0, FLASH_DICT_BASE
    mov   r1, r4
    mov   r3, r2
.Lcopy_exist:
    cmp   r3, #0
    beq   .Lwrite_hdr
    ldr   r5, [r0], #4
    str   r5, [r1], #4
    subs  r3, r3, #4
    b     .Lcopy_exist

.Lwrite_hdr:
    /* Write 24-byte metadata header at staging_base */
    mov32 r0, FLASH_MAGIC
    str   r0, [r4, #0]          /* MAGIC */
    mov32 r0, ROM_LATEST
    ldr   r0, [r0]
    str   r0, [r4, #4]          /* KERNEL_END */
    /* EXT_LATEST = tab[N-1].flash_nfa */
    ldr   r1, [sp, #8]          /* N */
    subs  r1, r1, #1
    lsls  r1, r1, #4
    mov32 r2, RELOC_TAB_BASE
    ldr   r0, [r2, r1]          /* dummy - need +8 */
    adds  r2, r2, r1
    ldr   r0, [r2, #8]          /* tab[N-1].flash_nfa */
    str   r0, [r4, #8]          /* EXT_LATEST */
    ldr   r0, [sp, #20]         /* final_flash_end */
    str   r0, [r4, #12]         /* EXT_END */
    ldr   r0, [sp, #24]         /* new_vdp */
    str   r0, [r4, #16]         /* EXT_VDP */
    movs  r0, #0
    str   r0, [r4, #20]         /* RESERVED */

    /* Emit and relocate each RAM word i = 0 .. N-1 */
    ldr   r1, [sp, #12]         /* existing_len */
    adds  r4, r4, r1            /* r4 = dst ptr in staging buffer */
    ldr   r5, [sp, #16]         /* r5 = cur_vdp (replayed identically to Pass 1) */
    mov32 r6, RELOC_TAB_BASE    /* r6 = &tab[i] */
    movs  r7, #0                /* r7 = i */

.Lp2_loop:
    ldr   r8, [sp, #8]          /* N */
    cmp   r7, r8
    bge   .Lp2_done

    ldr   r9,  [r6, #0]         /* ram_lfa */
    ldr   r10, [r6, #4]         /* ram_cfa */
    adds  r1, r7, #1
    cmp   r1, r8
    bge   10f
    ldr   r11, [r6, #16]        /* tab[i+1].ram_lfa */
    b     11f
10: ldr   r11, [sp, #4]         /* ram_here */
11:
    /* 5a. Relocate LFA (4 bytes) */
    ldr   r0, [r9]              /* old_link */
    mov32 r1, RAM_DICT_BASE
    cmp   r0, r1
    blo   12f
    ldr   r2, [sp, #4]          /* ram_here */
    cmp   r0, r2
    bhs   12f
    mov32 r1, RELOC_TAB_BASE
    ldr   r2, [sp, #8]
    bl    flash_lookup_ram_nfa
12: str   r0, [r4], #4

    /* 5b. Copy flags + counted name + alignment padding [ram_lfa+4 .. ram_cfa) */
    adds  r0, r9, #4
.Lcopy_hdr:
    cmp   r0, r10
    bhs   .Lhdr_copied
    ldrb  r1, [r0], #1
    strb  r1, [r4], #1
    b     .Lcopy_hdr
.Lhdr_copied:

    /* 5c. Decode RAM BL at ram_cfa and dispatch by word type */
    mov   r0, r10
    bl    flash_decode_bl       /* r0 = ram_target */

    /* Check ram_docolon (0x20001000) */
    mov32 r1, 0x20001000
    cmp   r0, r1
    beq   .Lp2_docolon

    /* Check ram_dovar (0x20001010) */
    mov32 r1, 0x20001010
    cmp   r0, r1
    beq   .Lp2_dovar

    /* Check ram_docon (0x20001008) */
    mov32 r1, 0x20001008
    cmp   r0, r1
    bne   13f
    mov32 r2, docon
    b     .Lp2_simple_copy
13:
    /* Check ram_douser (0x20001018) */
    mov32 r1, 0x20001018
    cmp   r0, r1
    bne   14f
    mov32 r2, douser
    b     .Lp2_simple_copy
14:
    /* Check ram_dodoes (0x20001020) */
    mov32 r1, 0x20001020
    cmp   r0, r1
    bne   15f
    mov32 r2, dodoes
    b     .Lp2_simple_copy
15:
    /* Direct target (e.g. DOES> child word): relocate if target is inside a RAM word */
    mov   r2, r0
    mov32 r1, RAM_DICT_BASE
    cmp   r2, r1
    blo   .Lp2_simple_copy
    ldr   r1, [sp, #4]          /* ram_here */
    cmp   r2, r1
    bhs   .Lp2_simple_copy
    /* Find word k whose [ram_cfa+4 .. ram_end) contains r2 */
    mov32 r0, RELOC_TAB_BASE
    movs  r1, #0
    ldr   r3, [sp, #8]          /* N */
.Lfind_does_w:
    cmp   r1, r3
    bge   .Lp2_simple_copy
    ldr   r12, [r0, #4]         /* tab[k].ram_cfa */
    adds  r12, r12, #4          /* ram_pfa[k] */
    cmp   r2, r12
    blo   16f
    /* Check against next word's ram_lfa or ram_here */
    adds  r12, r1, #1
    cmp   r12, r3
    bge   17f
    ldr   r12, [r0, #16]
    b     18f
17: ldr   r12, [sp, #4]
18: cmp   r2, r12
    bhs   16f
    /* Found word k! new_target = flash_cfa[k] + 4 + (r2 - (ram_cfa[k] + 4)) */
    ldr   r12, [r0, #4]         /* ram_cfa[k] */
    subs  r2, r2, r12
    ldr   r12, [r0, #12]        /* flash_cfa[k] */
    adds  r2, r2, r12
    b     .Lp2_simple_copy
16: adds  r0, r0, #16
    adds  r1, r1, #1
    b     .Lfind_does_w

.Lp2_simple_copy:
    /* Encode BL r2 at r4 (for tab[i].flash_cfa) */
    mov   r0, r4
    ldr   r1, [r6, #12]         /* flash_cfa */
    bl    flash_encode_bl
    adds  r4, r4, #4
    /* Copy PFA verbatim [ram_cfa+4 .. ram_end) */
    adds  r0, r10, #4
.Lcopy_pfa_raw:
    cmp   r0, r11
    bhs   .Lp2_align_next
    ldr   r1, [r0], #4
    str   r1, [r4], #4
    b     .Lcopy_pfa_raw

.Lp2_dovar:
    /* Writable variable/array: encode BL docon, emit cur_vdp as 4-byte PFA */
    mov   r0, r4
    ldr   r1, [r6, #12]         /* flash_cfa */
    mov32 r2, docon
    bl    flash_encode_bl
    adds  r4, r4, #4
    str   r5, [r4], #4          /* PFA = cur_vdp (writable SRAM address) */

    /* Copy live RAM data [ram_cfa+4 .. ram_end) into [cur_vdp ..) */
    adds  r0, r10, #4           /* src */
    subs  r2, r11, r0           /* ram_pfa_len */
    cmp   r2, #0
    bgt   19f
    /* Bare CREATE: zero 4 bytes */
    movs  r1, #0
    str   r1, [r5], #4
    b     .Lp2_align_next
19: adds  r2, r2, #3
    bics  r2, r2, #3            /* aligned len */
    mov   r3, r2
.Lcopy_var_live:
    cmp   r3, #0
    beq   .Lp2_align_next
    ldr   r1, [r0], #4
    str   r1, [r5], #4
    subs  r3, r3, #4
    b     .Lcopy_var_live

.Lp2_docolon:
    /* Encode BL docolon at r4 (for tab[i].flash_cfa) */
    mov   r0, r4
    ldr   r1, [r6, #12]         /* flash_cfa */
    mov32 r2, docolon
    bl    flash_encode_bl
    adds  r4, r4, #4

    /* Walk colon thread cells from r0 = ram_cfa + 4 to r11 = ram_end */
    adds  r0, r10, #4           /* r0 = src ptr */
.Lcolon_loop:
    cmp   r0, r11
    bhs   .Lp2_align_next
    ldr   r1, [r0], #4          /* r1 = cell */
    bic   r2, r1, #1            /* r2 = cell_even */

    /* Case A: LIT -> copy LIT, inspect next cell for ['] exact RAM CFA match */
    mov32 r3, LIT
    bic   r3, r3, #1
    cmp   r2, r3
    bne   .Lchk_xsquote
    str   r1, [r4], #4          /* emit LIT */
    cmp   r0, r11
    bhs   .Lp2_align_next
    ldr   r1, [r0], #4          /* inline literal */
    /* Only relocate if exact match to some tab[k].ram_cfa with Thumb bit set */
    tst   r1, #1
    beq   .Lemit_lit_raw
    bic   r2, r1, #1
    mov32 r3, RAM_DICT_BASE
    cmp   r2, r3
    blo   .Lemit_lit_raw
    ldr   r3, [sp, #4]
    cmp   r2, r3
    bhs   .Lemit_lit_raw
    push  {r0, r1}
    mov   r0, r2
    mov32 r1, RELOC_TAB_BASE
    ldr   r2, [sp, #16]         /* N (offset +8 due to push {r0, r1}) */
    bl    flash_lookup_ram_cfa
    mov   r2, r0
    pop   {r0, r1}
    cmp   r2, #0
    beq   .Lemit_lit_raw
    orr   r1, r2, #1            /* relocated XT for ['] */
.Lemit_lit_raw:
    str   r1, [r4], #4
    b     .Lcolon_loop

.Lchk_xsquote:
#if ENABLE_LOCALS
    /* Case A2: (LALLOC), (L@), (L!) -> copy XT + 1 raw 32-bit inline parameter cell */
    mov32 r3, XLOCAL_ALLOC
    bic   r3, r3, #1
    cmp   r2, r3
    beq   .Lemit_local_imm
    mov32 r3, XLOCAL_FETCH
    bic   r3, r3, #1
    cmp   r2, r3
    beq   .Lemit_local_imm
    mov32 r3, XLOCAL_STORE
    bic   r3, r3, #1
    cmp   r2, r3
    bne   .Lchk_flit
.Lemit_local_imm:
    str   r1, [r4], #4          /* emit locals XT */
    cmp   r0, r11
    bhs   .Lp2_align_next
    ldr   r1, [r0], #4          /* raw 32-bit inline param/offset */
    str   r1, [r4], #4
    b     .Lcolon_loop
#endif

.Lchk_flit:
#if ENABLE_FLOAT
    /* Case A3: (FLIT) -> copy XT + 1 raw 32-bit IEEE-754 float literal */
    mov32 r3, XFLIT
    bic   r3, r3, #1
    cmp   r2, r3
    bne   .Lchk_xsquote_real
    str   r1, [r4], #4          /* emit (FLIT) XT */
    cmp   r0, r11
    bhs   .Lp2_align_next
    ldr   r1, [r0], #4          /* raw 32-bit IEEE-754 float */
    str   r1, [r4], #4
    b     .Lcolon_loop
#endif

.Lchk_xsquote_real:
    /* Case B: XSQUOTE -> copy XSQUOTE + inline counted string aligned to 4 bytes */
    mov32 r3, XSQUOTE
    bic   r3, r3, #1
    cmp   r2, r3
    bne   .Lchk_branch
    str   r1, [r4], #4          /* emit XSQUOTE */
    cmp   r0, r11
    bhs   .Lp2_align_next
    ldrb  r3, [r0]              /* string length */
    adds  r3, r3, #4            /* +1 (len byte) + 3 (align) */
    bics  r3, r3, #3            /* byte count to copy (multiple of 4) */
.Lcopy_str:
    cmp   r3, #0
    beq   .Lcolon_loop
    cmp   r0, r11
    bhs   .Lp2_align_next
    ldr   r1, [r0], #4
    str   r1, [r4], #4
    subs  r3, r3, #4
    b     .Lcopy_str

.Lchk_branch:
    /* Case C: BRANCH, QBRANCH, XLOOP, XPLUSLOOP -> relocate next cell target */
    mov32 r3, BRANCH
    bic   r3, r3, #1
    cmp   r2, r3
    beq   .Ldo_branch
    mov32 r3, QBRANCH
    bic   r3, r3, #1
    cmp   r2, r3
    beq   .Ldo_branch
    mov32 r3, XLOOP
    bic   r3, r3, #1
    cmp   r2, r3
    beq   .Ldo_branch
    mov32 r3, XPLUSLOOP
    bic   r3, r3, #1
    cmp   r2, r3
    bne   .Lchk_xdoes

.Ldo_branch:
    str   r1, [r4], #4          /* emit branch XT */
    cmp   r0, r11
    bhs   .Lp2_align_next
    ldr   r1, [r0], #4          /* inline branch target */
    /* If target is inside this word [ram_cfa+4 .. ram_end], shift by (flash_cfa - ram_cfa) */
    adds  r2, r10, #4
    cmp   r1, r2
    blo   20f
    cmp   r1, r11
    bhi   20f
    subs  r1, r1, r10
    ldr   r2, [r6, #12]         /* flash_cfa */
    adds  r1, r1, r2
20: str   r1, [r4], #4
    b     .Lcolon_loop

.Lchk_xdoes:
    /* Case D: XDOES -> copy XDOES, re-encode next 4 bytes as BL dodoes */
    mov32 r3, XDOES
    bic   r3, r3, #1
    cmp   r2, r3
    bne   .Lnormal_xt
    str   r1, [r4], #4          /* emit XDOES */
    cmp   r0, r11
    bhs   .Lp2_align_next
    adds  r0, r0, #4            /* skip old BL ram_dodoes */
    push  {r0}
    /* flash_addr of this BL = FLASH_DICT_BASE + (r4 - staging_base) */
    ldr   r1, [sp, #32]         /* staging_base (offset +4 due to push {r0}) */
    subs  r1, r4, r1
    mov32 r2, FLASH_DICT_BASE
    adds  r1, r1, r2            /* flash_bl_addr */
    mov   r0, r4
    mov32 r2, dodoes
    bl    flash_encode_bl
    pop   {r0}
    adds  r4, r4, #4
    b     .Lcolon_loop

.Lnormal_xt:
    /* Normal threaded XT: relocate if in [RAM_DICT_BASE .. ram_here) */
    mov32 r3, RAM_DICT_BASE
    cmp   r2, r3
    blo   21f
    ldr   r3, [sp, #4]          /* ram_here */
    cmp   r2, r3
    bhs   21f
    push  {r0, r1}
    mov   r0, r2                /* cell_even */
    mov32 r1, RELOC_TAB_BASE
    ldr   r2, [sp, #16]         /* N (offset +8 due to push {r0, r1}) */
    bl    flash_lookup_ram_cfa
    mov   r2, r0
    pop   {r0, r1}
    cmp   r2, #0
    beq   21f
    and   r1, r1, #1            /* preserve Thumb bit */
    orr   r1, r1, r2
21: str   r1, [r4], #4
    b     .Lcolon_loop

.Lp2_align_next:
    adds  r6, r6, #16
    adds  r7, r7, #1
    b     .Lp2_loop

.Lp2_done:
    /* Pad staging buffer with 0xFFFFFFFF up to 8-byte aligned total_len */
    ldr   r0, [sp, #20]         /* final_flash_end */
    mov32 r1, FLASH_DICT_BASE
    subs  r2, r0, r1            /* r2 = total_len */
    ldr   r1, [sp, #28]         /* staging_base */
    adds  r3, r1, r2            /* staging_end */
    mvn   r0, #0                /* 0xFFFFFFFF */
.Lpad_8:
    cmp   r4, r3
    bhs   .Ldo_flash_ops
    str   r0, [r4], #4
    b     .Lpad_8

.Ldo_flash_ops:
    /* 6. Erase Flash region covering total_len bytes */
    mov   r0, r2                /* total_len */
    push  {r2}
    bl    flash_erase_dict
    pop   {r2}
    cmp   r0, #0
    beq   22f
    orr   r0, r0, #0x100        /* Erase error */
    b     .Lsave_exit
22:
    /* 7. Program staged image into FLASH_DICT_BASE */
    mov32 r0, FLASH_DICT_BASE
    ldr   r1, [sp, #28]         /* staging_base */
    /* r2 = total_len */
    bl    flash_program_buf
    cmp   r0, #0
    beq   23f
    orr   r0, r0, #0x200        /* Program error */
    b     .Lsave_exit
23:
    /* 8. Update live User Area: DP = RAM_DICT_BASE, LATEST = EXT_LATEST, VDP = new_vdp */
    ldr   r0, [sp, #0]          /* up */
    mov32 r1, RAM_DICT_BASE
    str   r1, [r0, #16]         /* DP */
    mov32 r1, FLASH_DICT_BASE
    ldr   r2, [r1, #8]          /* EXT_LATEST from newly programmed header */
    str   r2, [r0, #28]         /* LATEST */
    str   r2, [r0, #52]         /* LASTNFA */
    ldr   r2, [sp, #24]         /* new_vdp */
    str   r2, [r0, #40]         /* VDP */
    movs  r0, #0                /* Success */

.Lsave_exit:
    add   sp, sp, #32
    pop   {r4-r11, pc}

/* ===================================================================
 * Forth Primitives & High-Level Words for Flash Extended Dictionary
 * ===================================================================
 */

/* (FLASH-SAVE) ( -- status ) Low-level primitive calling forth_flash_save_impl */
    head XFLASHSAVE, "(FLASH-SAVE)", docode
        str   tos, [psp, #-4]!
        push  {r4-r11, lr}
        mov   r0, up
        bl    forth_flash_save_impl
        pop   {r4-r11, lr}
        /* r0 = status -> TOS */
        next

/* (FLASH-RESET) ( -- status ) Erase Flash extended dictionary and restore ROM end */
    head XFLASHRESET, "(FLASH-RESET)", docode
        str   tos, [psp, #-4]!
        push  {r4-r11, lr}
        movs  r0, #0            /* 0 => erase full 64 KB region */
        bl    flash_erase_dict
        pop   {r4-r11, lr}
        cmp   r0, #0
        bne   1f
        /* Restore User Area to ROM dictionary end */
        mov32 r1, RAM_DICT_BASE
        str   r1, [up, #16]     /* DP = 0x20002000 */
        mov32 r1, ROM_LATEST
        ldr   r1, [r1]
        str   r1, [up, #28]     /* LATEST = ROM_LATEST */
        str   r1, [up, #52]     /* LASTNFA = ROM_LATEST */
        add   r1, up, #28       /* FORTH-WORDLIST */
        str   r1, [up, #44]     /* CURRENT = FORTH-WORDLIST */
        str   r1, [up, #64]     /* CONTEXT[0] = FORTH-WORDLIST */
        movs  r1, #1
        str   r1, [up, #48]     /* ORDER# = 1 */
        mov32 r1, VAR_RAM_BASE
        str   r1, [up, #40]     /* VDP = 0x20018000 */
1:      next

/* (FLASH-USED) ( -- used_bytes vdp_bytes ) Returns Flash dict bytes & VDP bytes (0 0 if empty) */
    head XFLASHUSED, "(FLASH-USED)", docode
        str   tos, [psp, #-4]!
        mov32 r1, FLASH_DICT_BASE
        ldr   r2, [r1, #0]      /* MAGIC */
        mov32 r3, FLASH_MAGIC
        cmp   r2, r3
        bne   1f
        ldr   r2, [r1, #4]      /* KERNEL_END */
        mov32 r3, ROM_LATEST
        ldr   r3, [r3]
        cmp   r2, r3
        bne   1f
        ldr   r2, [r1, #12]     /* EXT_END */
        subs  r2, r2, r1        /* used_bytes */
        str   r2, [psp, #-4]!
        ldr   r0, [r1, #16]     /* EXT_VDP */
        mov32 r3, VAR_RAM_BASE
        subs  r0, r0, r3        /* vdp_bytes -> TOS */
        next
1:      movs  r2, #0
        str   r2, [psp, #-4]!
        movs  r0, #0
        next

/* FLASH-INFO ( -- ) Display Flash extended dictionary status */
    head FLASH_INFO, "FLASH-INFO", docolon
        .long XFLASHUSED        /* ( used vdp ) */
        .long OVERR, ZEROEQUAL, QBRANCH, 1f
        .long TWODROP
        .long XSQUOTE
        .byte (fi_empty_e - fi_empty_s)
fi_empty_s:
        .ascii "Flash dict: empty (0 / 65536 bytes)"
fi_empty_e:
        .balign 4
        .long TYPE, CR_WORD, EXIT
1:      .long XSQUOTE
        .byte (fi_used_e - fi_used_s)
fi_used_s:
        .ascii "Flash dict: "
fi_used_e:
        .balign 4
        .long TYPE
        .long SWOP, DOT         /* print used */
        .long XSQUOTE
        .byte (fi_mid_e - fi_mid_s)
fi_mid_s:
        .ascii "/ 65536 bytes, VDP="
fi_mid_e:
        .balign 4
        .long TYPE
        .long DOT               /* print vdp */
        .long XSQUOTE
        .byte (fi_end_e - fi_end_s)
fi_end_s:
        .ascii "bytes"
fi_end_e:
        .balign 4
        .long TYPE, CR_WORD, EXIT

/* FLASH-SAVE ( -- ) Relocate RAM words into Flash extended dictionary */
    head FLASH_SAVE, "FLASH-SAVE", docolon
        .long XFLASHSAVE        /* ( status ) */
        .long DUP, ZEROEQUAL, QBRANCH, 1f
        .long DROP
        .long LIT, 0, GILD_DP_ADDR, STORE
        .long XSQUOTE
        .byte (fs_ok_e - fs_ok_s)
fs_ok_s:
        .ascii "Flash saved. "
fs_ok_e:
        .balign 4
        .long TYPE
        .long FLASH_INFO, EXIT
1:      .long DUP, LIT, 1, EQUAL, QBRANCH, 2f
        .long DROP
        .long XSQUOTE
        .byte (fs_none_e - fs_none_s)
fs_none_s:
        .ascii "Nothing to save"
fs_none_e:
        .balign 4
        .long TYPE, CR_WORD, EXIT
2:      .long XSQUOTE
        .byte (fs_err_e - fs_err_s)
fs_err_s:
        .ascii "Flash save error: "
fs_err_e:
        .balign 4
        .long TYPE, DOT, CR_WORD, EXIT

/* FLASH-RESET ( -- ) Erase Flash extended dictionary and restore ROM end */
    head FLASH_RESET, "FLASH-RESET", docolon
        .long XFLASHRESET       /* ( status ) */
        .long DUP, ZEROEQUAL, QBRANCH, 1f
        .long DROP
        .long LIT, 0, GILD_DP_ADDR, STORE
        .long XSQUOTE
        .byte (fr_ok_e - fr_ok_s)
fr_ok_s:
        .ascii "Flash dictionary reset"
fr_ok_e:
        .balign 4
        .long TYPE, CR_WORD, EXIT
1:      .long XSQUOTE
        .byte (fr_err_e - fr_err_s)
fr_err_s:
        .ascii "Flash reset error: "
fr_err_e:
        .balign 4
        .long TYPE, DOT, CR_WORD, EXIT
