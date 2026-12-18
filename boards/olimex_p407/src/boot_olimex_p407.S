/* boot_olimex_p407.S -- Pure-Assembly Startup & Hardware Abstraction Layer
 * Target: Olimex STM32-P407 (STM32F407ZGT6, ARM Cortex-M4F, 168 MHz)
 *
 * Zero C runtime, zero STM32Cube HAL, zero libc.
 * Directly initializes:
 *   1. Vector Table (MSP = 0x20020000, Reset_Handler, minimal fault handlers)
 *   2. Enable Cortex-M4 FPU (CPACR CP10/CP11 full access)
 *   3. Enable PWR clock & Voltage Regulator Scale 1
 *   4. Enable 25.0 MHz HSE crystal & PLL (M=25, N=336, P=2 -> 168 MHz, Q=7 -> 48 MHz SDIO)
 *   5. Configure Flash Wait States (5 WS) + Prefetch + ART I/D-Cache
 *   6. Configure AHB (/1 = 168 MHz), APB1 (/4 = 42 MHz), APB2 (/2 = 84 MHz)
 *   7. Enable GPIOC, GPIOD, GPIOE, USART6 clocks
 *   8. Turn on Status LED STAT1 on PE2
 *   9. Configure USART6 (RS232_1: PC6 TX, PC7 RX, AF8) at 115200 8N1
 *  10. Branch directly to forth_cold (CamelForth DTC kernel)
 */

    .syntax unified
    .cpu cortex-m4
    .thumb

    .macro mov32 reg, val
        movw \reg, #:lower16:\val
        movt \reg, #:upper16:\val
    .endm

/* ===================================================================
 * Vector Table (.isr_vector)
 * =================================================================== */
    .section .isr_vector, "a", %progbits
    .align 2
    .global g_pfnVectors
g_pfnVectors:
    .long 0x20020000            /* 0: Initial Stack Pointer (128 KB SRAM1 top) */
    .long Reset_Handler         /* 1: Reset */
    .long Default_Handler       /* 2: NMI */
    .long Default_Handler       /* 3: HardFault */
    .long Default_Handler       /* 4: MemManage */
    .long Default_Handler       /* 5: BusFault */
    .long Default_Handler       /* 6: UsageFault */
    .long 0, 0, 0, 0            /* 7-10: Reserved */
    .long Default_Handler       /* 11: SVCall */
    .long Default_Handler       /* 12: Debug Monitor */
    .long 0                     /* 13: Reserved */
    .long Default_Handler       /* 14: PendSV */
    .long SysTick_Handler       /* 15: SysTick */

    .text
    .align 2
    .global Default_Handler
    .thumb_func
Default_Handler:
    b .

    .global SysTick_Handler
    .thumb_func
SysTick_Handler:
    bx lr

/* ===================================================================
 * Reset_Handler: Bare-Metal Hardware Bring-up
 * =================================================================== */
    .section .text.Reset_Handler, "ax", %progbits
    .global Reset_Handler
    .type Reset_Handler, %function
    .thumb_func
Reset_Handler:
    /* Set stack pointer to top of SRAM (0x20020000) */
    mov32 r0, 0x20020000
    mov   sp, r0

    /* 1. Enable FPU (CP10 and CP11 Full Access in SCB->CPACR) */
    mov32 r0, 0xE000ED88        /* SCB_CPACR */
    ldr   r1, [r0]
    orr   r1, r1, #(0xF << 20)  /* Full access CP10, CP11 */
    str   r1, [r0]
    dsb
    isb

    /* 2. Enable Power Interface Clock & Voltage Scaling */
    mov32 r0, 0x40023840        /* RCC_APB1ENR */
    ldr   r1, [r0]
    orr   r1, r1, #(1 << 28)    /* PWREN */
    str   r1, [r0]

    mov32 r0, 0x40007000        /* PWR_CR */
    ldr   r1, [r0]
    orr   r1, r1, #(1 << 14)    /* VOS = 1 (Scale 1 for <= 168 MHz) */
    str   r1, [r0]

    /* 3. Enable 25.0 MHz HSE Crystal Oscillator */
    mov32 r0, 0x40023800        /* RCC_CR */
    ldr   r1, [r0]
    orr   r1, r1, #(1 << 16)    /* HSEON */
    str   r1, [r0]

1:  ldr   r1, [r0]
    tst   r1, #(1 << 17)        /* Wait for HSERDY */
    beq   1b

    /* 4. Configure Flash Latency (5 WS @ 168 MHz) and ART Caches */
    mov32 r0, 0x40023C00        /* FLASH_ACR */
    mov32 r1, 0x00000705        /* Latency 5 + PRFTEN (8) + ICEN (9) + DCEN (10) */
    str   r1, [r0]

    /* 5. Configure Bus Prescalers: AHB /1 (168 MHz), APB1 /4 (42 MHz), APB2 /2 (84 MHz) */
    mov32 r0, 0x40023808        /* RCC_CFGR */
    ldr   r1, [r0]
    mov32 r2, 0xFFFF030C
    and   r1, r1, r2
    mov32 r2, 0x00009400        /* PPRE2 = 4 (/2), PPRE1 = 5 (/4), HPRE = 0 (/1) */
    orr   r1, r1, r2
    str   r1, [r0]

    /* 6. Configure Main PLL:
     * Source = HSE (25 MHz)
     * PLLM = 25 (VCO in = 1 MHz)
     * PLLN = 336 (VCO out = 336 MHz)
     * PLLP = 2 (/2 -> SYSCLK = 168 MHz)
     * PLLQ = 7 (USB/SDIO = 48 MHz)
     * Value: (7 << 24) | (1 << 22) | (0 << 16) | (336 << 6) | 25 = 0x07405419
     */
    mov32 r0, 0x40023804        /* RCC_PLLCFGR */
    mov32 r1, 0x07405419
    str   r1, [r0]

    /* 7. Enable PLL and wait for lock */
    mov32 r0, 0x40023800        /* RCC_CR */
    ldr   r1, [r0]
    orr   r1, r1, #(1 << 24)    /* PLLON */
    str   r1, [r0]

2:  ldr   r1, [r0]
    tst   r1, #(1 << 25)        /* Wait for PLLRDY */
    beq   2b

    /* 8. Switch SYSCLK to PLL */
    mov32 r0, 0x40023808        /* RCC_CFGR */
    ldr   r1, [r0]
    bic   r1, r1, #0x03
    orr   r1, r1, #0x02         /* SW = 2 (PLL) */
    str   r1, [r0]

3:  ldr   r1, [r0]
    and   r2, r1, #0x0C         /* SWS bits [3:2] */
    cmp   r2, #0x08             /* SWS == 0b10 (PLL)? */
    bne   3b

    /* 9. Enable Peripheral Clocks: GPIOC, GPIOD, GPIOE, GPIOG, Console USART */
    mov32 r0, 0x40023830        /* RCC_AHB1ENR */
    ldr   r1, [r0]
    orr   r1, r1, #((1 << 2) | (1 << 3) | (1 << 4) | (1 << 6)) /* C | D | E | G */
    str   r1, [r0]

#if defined(P407_CONSOLE_RS232_2) && (P407_CONSOLE_RS232_2 != 0)
    /* RS232_2: USART3 on APB1 (42 MHz), PD8 TX / PD9 RX (AF7) */
    .equ P407_USART_BASE, 0x40004800
    mov32 r0, 0x40023840        /* RCC_APB1ENR */
    ldr   r1, [r0]
    orr   r1, r1, #(1 << 18)    /* USART3EN */
    str   r1, [r0]
#else
    /* RS232_1: USART6 on APB2 (84 MHz), PC6 TX / PG9 RX (AF8) */
    .equ P407_USART_BASE, 0x40011400
    mov32 r0, 0x40023844        /* RCC_APB2ENR */
    ldr   r1, [r0]
    orr   r1, r1, #(1 << 5)     /* USART6EN */
    str   r1, [r0]
#endif

    /* 10. Configure Status LED STAT1 on PE2 (Output PP) */
    mov32 r0, 0x40021000        /* GPIOE_BASE */
    ldr   r1, [r0, #0x00]       /* GPIOE_MODER */
    bic   r1, r1, #(3 << 4)
    orr   r1, r1, #(1 << 4)     /* Pin 2: 01b (Output) */
    str   r1, [r0, #0x00]
    movs  r1, #(1 << 2)         /* Set PE2 HIGH (STAT1 ON) */
    str   r1, [r0, #0x18]       /* GPIOE_BSRR */

#if defined(P407_CONSOLE_RS232_2) && (P407_CONSOLE_RS232_2 != 0)
    /* 11. Configure USART3 (RS232_2): PD8 (TX, AF7) and PD9 (RX, AF7) */
    mov32 r0, 0x40020C00        /* GPIOD_BASE */
    ldr   r1, [r0, #0x00]       /* MODER: PD8/PD9 = 10b (AF) */
    bic   r1, r1, #(0xF << 16)
    orr   r1, r1, #(0xA << 16)
    str   r1, [r0, #0x00]
    ldr   r1, [r0, #0x08]       /* OSPEEDR: Very High */
    orr   r1, r1, #(0xF << 16)
    str   r1, [r0, #0x08]
    ldr   r1, [r0, #0x0C]       /* PUPDR: Pull-up */
    bic   r1, r1, #(0xF << 16)
    orr   r1, r1, #(0x5 << 16)
    str   r1, [r0, #0x0C]
    ldr   r1, [r0, #0x24]       /* AFRH: PD8=AF7 [3:0], PD9=AF7 [7:4] */
    bic   r1, r1, #0xFF
    orr   r1, r1, #0x77
    str   r1, [r0, #0x24]

    /* 12. Configure USART3 Baud Rate (115200 baud @ 42 MHz APB1) */
    mov32 r0, P407_USART_BASE
    mov32 r1, 0x016C            /* 42000000 / (16 * 115200) = 22.786 -> 0x16C */
    str   r1, [r0, #0x08]
#else
    /* 11. Configure USART6 (RS232_1): PC6 (TX, AF8) and PG9 (RX, AF8) */
    mov32 r0, 0x40020800        /* GPIOC_BASE */
    /* PC6 MODER [13:12] = 10b (AF) */
    ldr   r1, [r0, #0x00]
    bic   r1, r1, #(3 << 12)
    orr   r1, r1, #(2 << 12)
    str   r1, [r0, #0x00]
    /* PC6 OSPEEDR [13:12] = 11b */
    ldr   r1, [r0, #0x08]
    orr   r1, r1, #(3 << 12)
    str   r1, [r0, #0x08]
    /* PC6 PUPDR [13:12] = 01b (Pull-up) */
    ldr   r1, [r0, #0x0C]
    bic   r1, r1, #(3 << 12)
    orr   r1, r1, #(1 << 12)
    str   r1, [r0, #0x0C]
    /* PC6 AFRL [27:24] = AF8 */
    ldr   r1, [r0, #0x20]
    bic   r1, r1, #(0xF << 24)
    orr   r1, r1, #(0x8 << 24)
    str   r1, [r0, #0x20]

    mov32 r0, 0x40021800        /* GPIOG_BASE */
    /* PG9 MODER [19:18] = 10b (AF) */
    ldr   r1, [r0, #0x00]
    bic   r1, r1, #(3 << 18)
    orr   r1, r1, #(2 << 18)
    str   r1, [r0, #0x00]
    /* PG9 OSPEEDR [19:18] = 11b */
    ldr   r1, [r0, #0x08]
    orr   r1, r1, #(3 << 18)
    str   r1, [r0, #0x08]
    /* PG9 PUPDR [19:18] = 01b (Pull-up) */
    ldr   r1, [r0, #0x0C]
    bic   r1, r1, #(3 << 18)
    orr   r1, r1, #(1 << 18)
    str   r1, [r0, #0x0C]
    /* PG9 AFRH [7:4] = AF8 */
    ldr   r1, [r0, #0x24]
    bic   r1, r1, #(0xF << 4)
    orr   r1, r1, #(0x8 << 4)
    str   r1, [r0, #0x24]

    /* 12. Configure USART6 Baud Rate (115200 baud @ 84 MHz APB2) */
    mov32 r0, P407_USART_BASE
    mov32 r1, 0x02D9            /* BRR: 84000000 / (16 * 115200) = 45.573 -> 0x2D9 */
    str   r1, [r0, #0x08]       /* USART_BRR */
#endif

    /* Enable Console USART, Transmitter, and Receiver */
    mov32 r1, 0x200C            /* UE (13) | TE (3) | RE (2) */
    str   r1, [r0, #0x0C]       /* USART_CR1 */

    /* 12b. Zero .bss section (_sbss .. _ebss) */
    ldr   r0, =_sbss
    ldr   r1, =_ebss
    movs  r2, #0
.Lbss_zero:
    cmp   r0, r1
    bhs   .Lbss_done
    str   r2, [r0], #4
    b     .Lbss_zero
.Lbss_done:

    /* 13. Jump directly to CamelForth COLD start in forth_m4_prim.inc */
    b     forth_cold

    .size Reset_Handler, .-Reset_Handler

/* ===================================================================
 * Native Assembly Console I/O Routines for STM32F407 USART6 (RS232_1)
 * =================================================================== */

    .text

/* forth_tx_char ( uint8_t c [R0] -- void ) */
    .global forth_tx_char
    .thumb_func
forth_tx_char:
    mov32 r1, P407_USART_BASE
1:  ldr   r2, [r1, #0x00]       /* USART_SR */
    tst   r2, #(1 << 7)         /* TXE (bit 7) */
    beq   1b
    strb  r0, [r1, #0x04]       /* USART_DR = c */
    bx    lr

/* forth_rx_ready ( void -- int32_t flag [R0] ) */
    .global forth_rx_ready
    .thumb_func
forth_rx_ready:
    mov32 r1, P407_USART_BASE
    ldr   r0, [r1, #0x00]       /* USART_SR */
    tst   r0, #0x0F             /* ORE, NE, FE, PE */
    beq   1f
    ldrb  r2, [r1, #0x04]       /* Clear error flags */
1:  ldr   r0, [r1, #0x00]
    tst   r0, #(1 << 5)         /* RXNE (bit 5) */
    ite   ne
    mvnne r0, #0
    moveq r0, #0
    bx    lr

/* forth_rx_char ( void -- uint8_t c [R0] ) */
    .global forth_rx_char
    .thumb_func
forth_rx_char:
    mov32 r1, P407_USART_BASE
1:  ldr   r0, [r1, #0x00]
    tst   r0, #0x0F
    beq   2f
    ldrb  r2, [r1, #0x04]
2:  ldr   r0, [r1, #0x00]
    tst   r0, #(1 << 5)
    beq   1b
    ldrb  r0, [r1, #0x04]
    bx    lr

/* ===================================================================
 * Native Assembly Flash IAP Drivers for STM32F407ZGT6 (RM0090 Ch. 3)
 * Extended Dictionary Region: 0x08010000 - 0x0801FFFF (Sector 4, 64 KB)
 * =================================================================== */

    .equ F4_FLASH_BASE,     0x40023C00
    .equ F4_FLASH_ACR,      0x00
    .equ F4_FLASH_KEYR,     0x04
    .equ F4_FLASH_SR,       0x0C
    .equ F4_FLASH_CR,       0x10
    .equ F4_FLASH_SR_ERR,   0x000000F2
    .equ F4_FLASH_SR_CLR,   0x000000F3

    .thumb_func
f4_flash_flush_caches:
    ldr   r0, [r4, #F4_FLASH_ACR]
    bic   r1, r0, #(3 << 9)
    str   r1, [r4, #F4_FLASH_ACR]
    orr   r1, r1, #(3 << 11)
    str   r1, [r4, #F4_FLASH_ACR]
    bic   r1, r1, #(3 << 11)
    str   r1, [r4, #F4_FLASH_ACR]
    str   r0, [r4, #F4_FLASH_ACR]
    dsb
    isb
    bx    lr

    .global flash_erase_dict
    .thumb_func
flash_erase_dict:
    push  {r4-r5, lr}
    mov32 r4, F4_FLASH_BASE
    cpsid i
1:  ldr   r1, [r4, #F4_FLASH_SR]
    tst   r1, #(1 << 16)
    bne   1b
    ldr   r1, [r4, #F4_FLASH_CR]
    tst   r1, #(1 << 31)
    beq   2f
    mov32 r1, 0x45670123
    str   r1, [r4, #F4_FLASH_KEYR]
    mov32 r1, 0xCDEF89AB
    str   r1, [r4, #F4_FLASH_KEYR]
2:  mov32 r1, F4_FLASH_SR_CLR
    str   r1, [r4, #F4_FLASH_SR]
    mov32 r1, ((2 << 8) | (4 << 3) | (1 << 1))
    str   r1, [r4, #F4_FLASH_CR]
    orr   r1, r1, #(1 << 16)
    str   r1, [r4, #F4_FLASH_CR]
    dsb
3:  ldr   r1, [r4, #F4_FLASH_SR]
    tst   r1, #(1 << 16)
    bne   3b
    mov32 r2, F4_FLASH_SR_ERR
    ands  r5, r1, r2
    mov32 r1, (1 << 31)
    str   r1, [r4, #F4_FLASH_CR]
    bl    f4_flash_flush_caches
    cpsie i
    mov   r0, r5
    pop   {r4-r5, pc}

    .global flash_program_buf
    .thumb_func
flash_program_buf:
    push  {r4-r7, lr}
    mov   r5, r0
    mov   r6, r1
    mov   r7, r2
    mov32 r4, F4_FLASH_BASE
    cpsid i
1:  ldr   r0, [r4, #F4_FLASH_SR]
    tst   r0, #(1 << 16)
    bne   1b
    ldr   r0, [r4, #F4_FLASH_CR]
    tst   r0, #(1 << 31)
    beq   2f
    mov32 r0, 0x45670123
    str   r0, [r4, #F4_FLASH_KEYR]
    mov32 r0, 0xCDEF89AB
    str   r0, [r4, #F4_FLASH_KEYR]
2:  mov32 r0, F4_FLASH_SR_CLR
    str   r0, [r4, #F4_FLASH_SR]
    mov32 r0, ((2 << 8) | (1 << 0))
    str   r0, [r4, #F4_FLASH_CR]
    movs  r3, #0
3:  cmp   r7, #4
    blo   5f
    ldr   r0, [r6], #4
    str   r0, [r5], #4
    dsb
4:  ldr   r0, [r4, #F4_FLASH_SR]
    tst   r0, #(1 << 16)
    bne   4b
    mov32 r1, F4_FLASH_SR_ERR
    ands  r3, r0, r1
    bne   5f
    subs  r7, r7, #4
    b     3b
5:  mov32 r0, (1 << 31)
    str   r0, [r4, #F4_FLASH_CR]
    bl    f4_flash_flush_caches
    cpsie i
    mov   r0, r3
    pop   {r4-r7, pc}
