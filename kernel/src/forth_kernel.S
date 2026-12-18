/* forth_kernel.S -- ARM Cortex-M4 CamelForth Direct-Threaded Kernel
 *
 * Combines:
 *   - Forth VM register definitions & macros
 *   - Dictionary macros (head, immed)
 *   - forth_m4_prim.inc (Machine code primitives)
 *   - forth_m4_d.inc    (Architecture & Model Dependencies)
 *   - forth_m4_high.inc (High-Level Words)
 *   - Initial UINIT image with ROM_LATEST
 */

    .syntax unified
    .thumb
    .fpu fpv4-sp-d16

    /* Forth VM Register Allocation (ARM Cortex-M4 Low Registers) */
    tos .req r0   /* Top of Stack (data stack) */
    w   .req r1   /* Working register / CFA */
    t1  .req r2   /* Scratch temporary 1 */
    t2  .req r3   /* Scratch temporary 2 */
    f_ip .req r4  /* Forth Instruction Pointer (r4) */
#define f_ip r4
    psp .req r5   /* Parameter Stack Pointer */
    rsp .req r6   /* Return Stack Pointer */
    up  .req r7   /* User Area Base Pointer */

    /* Inner Interpreter Macro */
    .macro next
        ldr.w w, [f_ip], #4
        bx    w
    .endm

    /* 32-bit immediate load macro for Cortex-M */
    .macro mov32 reg, val
        movw \reg, #:lower16:\val
        movt \reg, #:upper16:\val
    .endm

    .equ docode, 0
    .set link, 0

    /* Forward Equates */
    .equ EXIT_XT, EXIT
    .equ LIT_XT,  LIT
    .equ COLD_XT, COLD

    /* Dictionary Header Macros */
    .macro head label, name, action
        .balign 4
        .long link
        .byte 0                /* 0 = normal word */
    98:
        .set link, 98b         /* link points to NFA */
        .byte 99f - 97f        /* string length */
    97:
        .ascii "\name"
    99:
        .balign 4
    .global \label
    .thumb_func
    \label:
        .ifnc \action, docode
        bl \action
        .endif
    .endm

    .macro immed label, name, action
        .balign 4
        .long link
        .byte 1                /* 1 = immediate word */
    98:
        .set link, 98b         /* link points to NFA */
        .byte 99f - 97f        /* string length */
    97:
        .ascii "\name"
    99:
        .balign 4
    .global \label
    .thumb_func
    \label:
        .ifnc \action, docode
        bl \action
        .endif
    .endm

    .text

/* Build-Time Optional Word-Set Feature Flags (override via -D in platformio.ini) */
#ifndef ENABLE_FLASH_DICT
#define ENABLE_FLASH_DICT 1
#endif
#ifndef ENABLE_LOCALS
#define ENABLE_LOCALS 1
#endif
#ifndef ENABLE_SD
#define ENABLE_SD 1
#endif
#ifndef ENABLE_BLOCK
#define ENABLE_BLOCK ENABLE_SD
#endif
#ifndef ENABLE_EDITOR
#define ENABLE_EDITOR ENABLE_BLOCK
#endif
#ifndef ENABLE_FLOAT
#define ENABLE_FLOAT 1
#endif
#ifndef ENABLE_DOUBLE
#define ENABLE_DOUBLE 1
#endif
#ifndef ENABLE_STRING
#define ENABLE_STRING 1
#endif
#ifndef ENABLE_TOOLS
#define ENABLE_TOOLS 1
#endif
#ifndef ENABLE_MEMORY
#define ENABLE_MEMORY 1
#endif
#ifndef ENABLE_XCHAR
#define ENABLE_XCHAR 1
#endif
#ifndef ENABLE_FILE
#define ENABLE_FILE ENABLE_SD
#endif
#ifndef ENABLE_FACILITY_EXT
#define ENABLE_FACILITY_EXT 1
#endif

    /* Include Primitives */
#include "forth_m4_prim.inc"

    /* Include Architecture Dependencies */
#include "forth_m4_d.inc"

    /* Target MCU Identification for COLD Banner */
#ifndef TARGET_MCU_NAME
#if defined(STM32F407xx)
#define TARGET_MCU_NAME "STM32F407"
#elif defined(STM32G474xx)
#define TARGET_MCU_NAME "STM32G474"
#else
#define TARGET_MCU_NAME "Cortex-M4"
#endif
#endif

    /* Include High-Level Words */
#include "forth_m4_high.inc"

    /* Initial User Area Image (copied to 0x20001040 on cold boot) */
    .balign 4
    .global uinit_data
uinit_data:
    .long 0                      /* 0: U0 / reserved (+0) */
    .long 0                      /* 1: >IN = 0 (+4) */
    .long 10                     /* 2: BASE = 10 (+8) */
    .long 0                      /* 3: STATE = 0 (+12) */
    .long 0x20002000             /* 4: DP = start of RAM dictionary (+16) */
    .long 0, 0                   /* 5, 6: 'SOURCE (+20, +24) */
    .long link                   /* 7: LATEST / FORTH-WORDLIST head (+28) */
    .long 0x20001200             /* 8: HP = PAD (+32) */
    .long 0x20001600             /* 9: LP (+36) */
    .long 0x20018000             /* 10: VDP = start of flashed variable RAM (+40) */
    .long 0x2000105C             /* 11: CURRENT = UP+28 (FORTH-WORDLIST) (+44) */
    .long 1                      /* 12: ORDER# = 1 (+48) */
    .long link                   /* 13: LASTNFA = last word in ROM (+52) */
    .long 0x20001000             /* 14: LOCSP = top of runtime locals stack (+56) */
    .long 0                      /* 15: LOCAL# = 0 (+60) */

