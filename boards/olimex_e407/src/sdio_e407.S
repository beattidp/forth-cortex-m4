/* sdio_e407.S -- Pure-Assembly STM32F407 SDIO microSD Driver for Olimex STM32-E407
 *
 * Hardware Wiring (Olimex STM32-E407):
 *   PC8  : SDIO_D0  (AF12, Very High Speed, Pull-Up)
 *   PC9  : SDIO_D1  (AF12, Very High Speed, Pull-Up)
 *   PC10 : SDIO_D2  (AF12, Very High Speed, Pull-Up)
 *   PC11 : SDIO_D3  (AF12, Very High Speed, Pull-Up)
 *   PC12 : SDIO_CK  (AF12, Very High Speed, No Pull)
 *   PD2  : SDIO_CMD (AF12, Very High Speed, Pull-Up)
 *
 * Clocking:
 *   PLLQ = 7 in boot_olimex_e407.S -> SDIOCLK = 48.0 MHz.
 *   Init clock : CLKDIV = 118 -> 48 MHz / 120 = 400 kHz (1-bit bus)
 *   Data clock : CLKDIV = 6   -> 48 MHz / 8   = 6.0 MHz (1-bit polled FIFO, HWFC_EN = 0)
 *
 * Exported AAPCS HAL Functions:
 *   sd_init()                          -> r0 (0 = OK, negative = error code)
 *   sd_read_sector(r0=lba, r1=buf)     -> r0 (0 = OK, negative = error code)
 *   sd_write_sector(r0=lba, r1=buf)    -> r0 (0 = OK, negative = error code)
 *   sd_get_info()                      -> r0 (&sd_state: [init, is_sdhc, rca, sectors])
 */

    .syntax unified
    .cpu cortex-m4
    .thumb

    .macro mov32 reg, val
        movw \reg, #:lower16:\val
        movt \reg, #:upper16:\val
    .endm

    .equ RCC_APB2ENR,   0x40023844
    .equ GPIOC_BASE,    0x40020800
    .equ GPIOD_BASE,    0x40020C00

    .equ SDIO_BASE,     0x40012C00
    .equ SDIO_POWER,    0x00
    .equ SDIO_CLKCR,    0x04
    .equ SDIO_ARG,      0x08
    .equ SDIO_CMD,      0x0C
    .equ SDIO_RESPCMD,  0x10
    .equ SDIO_RESP1,    0x14
    .equ SDIO_RESP2,    0x18
    .equ SDIO_RESP3,    0x1C
    .equ SDIO_RESP4,    0x20
    .equ SDIO_DTIMER,   0x24
    .equ SDIO_DLEN,     0x28
    .equ SDIO_DCTRL,    0x2C
    .equ SDIO_STA,      0x34
    .equ SDIO_ICR,      0x38
    .equ SDIO_FIFO,     0x80

    .equ SDIO_ICR_ALL,  0x00C007FF
    .equ SD_INIT_MAGIC, 0x53444F4B  /* "SDOK" */

/* ===================================================================
 * Driver State (.bss, 16 bytes)
 * =================================================================== */
    .bss
    .balign 4
sd_state:
    .space 16           /* +0: init, +4: is_sdhc, +8: rca<<16, +12: sectors */

    .text

/* Small busy delay (~r0 * 4 cycles at 168 MHz) */
    .thumb_func
sd_delay:
1:  subs  r0, r0, #1
    bne   1b
    bx    lr

/* sd_send_cmd ( r0 = cmd_index, r1 = arg, r2 = resp_type [0=none, 1=short, 3=long], r3 = ignore_crc )
 * Returns: r0 = 0 on OK, or -1 (timeout) / -2 (CRC fail)
 * Leaves SDIO_RESP1..4 valid.
 */
    .thumb_func
sd_send_cmd:
    push  {r4-r6, lr}
    mov32 r4, SDIO_BASE
    mov32 r5, SDIO_ICR_ALL
    str   r5, [r4, #SDIO_ICR]
    str   r1, [r4, #SDIO_ARG]

    /* Build CMD register: index | (resp_type << 6) | CPSMEN (bit 10) */
    and   r5, r0, #0x3F
    orr   r5, r5, r2, lsl #6
    orr   r5, r5, #(1 << 10)
    str   r5, [r4, #SDIO_CMD]

    mov32 r6, 0x00100000        /* software timeout counter */
    cmp   r2, #0
    bne   2f

    /* Wait for CMDSENT (bit 7) */
1:  ldr   r5, [r4, #SDIO_STA]
    tst   r5, #(1 << 7)
    bne   5f
    subs  r6, r6, #1
    bne   1b
    mov   r0, #-1
    pop   {r4-r6, pc}

    /* Wait for CMDREND (bit 6), CTIMEOUT (bit 2), or CCRCFAIL (bit 0) */
2:  ldr   r5, [r4, #SDIO_STA]
    tst   r5, #((1 << 6) | (1 << 2) | (1 << 0))
    bne   3f
    subs  r6, r6, #1
    bne   2b
    mov   r0, #-1
    pop   {r4-r6, pc}

3:  tst   r5, #(1 << 2)         /* CTIMEOUT? */
    beq   4f
    mov   r0, #-1
    pop   {r4-r6, pc}

4:  tst   r5, #(1 << 0)         /* CCRCFAIL? */
    beq   5f
    cmp   r3, #0                /* ignore_crc (e.g. ACMD41 R3)? */
    bne   5f
    mov   r0, #-2
    pop   {r4-r6, pc}

5:  mov32 r5, SDIO_ICR_ALL
    str   r5, [r4, #SDIO_ICR]
    movs  r0, #0
    pop   {r4-r6, pc}

/* ===================================================================
 * sd_get_info() -> r0 = &sd_state
 * Invalidates sd_state.init if RCC_APB2ENR.SDIOEN == 0 (warm MCU reset).
 * =================================================================== */
    .global sd_get_info
    .thumb_func
sd_get_info:
    mov32 r0, sd_state
    mov32 r1, RCC_APB2ENR
    ldr   r2, [r1]
    tst   r2, #(1 << 11)        /* SDIOEN still enabled? */
    bne   1f
    movs  r2, #0
    str   r2, [r0, #0]          /* clear stale SRAM init magic after warm reset */
1:  bx    lr

/* ===================================================================
 * sd_init() -> r0 (0 = OK, negative = error)
 * =================================================================== */
    .global sd_init
    .thumb_func
sd_init:
    push  {r4-r8, lr}

    /* Clear sd_state */
    mov32 r4, sd_state
    movs  r0, #0
    str   r0, [r4, #0]
    str   r0, [r4, #4]
    str   r0, [r4, #8]
    str   r0, [r4, #12]

    /* 1. Enable SDIO clock (RCC_APB2ENR bit 11) */
    mov32 r0, RCC_APB2ENR
    ldr   r1, [r0]
    orr   r1, r1, #(1 << 11)
    str   r1, [r0]
    dsb

    /* 2. Configure GPIOC PC8..PC12 as AF12 (SDIO) */
    mov32 r0, GPIOC_BASE
    /* MODER: pins 8..12 [25:16] = 10b (0x2AA) */
    ldr   r1, [r0, #0x00]
    mov32 r2, 0x03FF0000
    bic   r1, r1, r2
    mov32 r2, 0x02AA0000
    orr   r1, r1, r2
    str   r1, [r0, #0x00]
    /* OSPEEDR: pins 8..12 Very High Speed (11b = 0x3FF) */
    ldr   r1, [r0, #0x08]
    mov32 r2, 0x03FF0000
    orr   r1, r1, r2
    str   r1, [r0, #0x08]
    /* PUPDR: pins 8..11 Pull-Up (01b), pin 12 (CK) No Pull (00b) */
    ldr   r1, [r0, #0x0C]
    mov32 r2, 0x03FF0000
    bic   r1, r1, r2
    mov32 r2, 0x00550000
    orr   r1, r1, r2
    str   r1, [r0, #0x0C]
    /* AFRH (offset 0x24): pins 8..12 = AF12 (0xC) -> bits [19:0] = 0x000CCCCC */
    ldr   r1, [r0, #0x24]
    mov32 r2, 0x000FFFFF
    bic   r1, r1, r2
    mov32 r2, 0x000CCCCC
    orr   r1, r1, r2
    str   r1, [r0, #0x24]

    /* 3. Configure GPIOD PD2 as AF12 (SDIO_CMD) */
    mov32 r0, GPIOD_BASE
    /* MODER: pin 2 [5:4] = 10b */
    ldr   r1, [r0, #0x00]
    bic   r1, r1, #(3 << 4)
    orr   r1, r1, #(2 << 4)
    str   r1, [r0, #0x00]
    /* OSPEEDR: pin 2 Very High Speed (11b) */
    ldr   r1, [r0, #0x08]
    orr   r1, r1, #(3 << 4)
    str   r1, [r0, #0x08]
    /* PUPDR: pin 2 Pull-Up (01b) */
    ldr   r1, [r0, #0x0C]
    bic   r1, r1, #(3 << 4)
    orr   r1, r1, #(1 << 4)
    str   r1, [r0, #0x0C]
    /* AFRL (offset 0x20): pin 2 [11:8] = AF12 (0xC) */
    ldr   r1, [r0, #0x20]
    bic   r1, r1, #(0xF << 8)
    orr   r1, r1, #(0xC << 8)
    str   r1, [r0, #0x20]

    /* 4. Power on SDIO & set 400 kHz 1-bit init clock */
    mov32 r5, SDIO_BASE
    movs  r0, #0
    str   r0, [r5, #SDIO_POWER]
    mov32 r0, 10000
    bl    sd_delay

    movs  r0, #0x03             /* Power ON */
    str   r0, [r5, #SDIO_POWER]
    mov32 r0, 10000
    bl    sd_delay

    mov32 r0, (118 | (1 << 8))  /* CLKDIV=118 (400 kHz), CLKEN=1, 1-bit bus */
    str   r0, [r5, #SDIO_CLKCR]
    mov32 r0, 20000             /* > 74 SDIO clocks at 400 kHz */
    bl    sd_delay

    /* 5. CMD0: GO_IDLE_STATE */
    movs  r0, #0
    movs  r1, #0
    movs  r2, #0
    movs  r3, #0
    bl    sd_send_cmd
    cmp   r0, #0
    bne   .Lsd_fail_cmd0

    mov32 r0, 10000
    bl    sd_delay

    /* 6. CMD8: SEND_IF_COND (0x1AA) -> check SDv2 */
    movs  r0, #8
    mov32 r1, 0x000001AA
    movs  r2, #1                /* short response R7 */
    movs  r3, #0
    bl    sd_send_cmd
    movs  r6, #0                /* r6 = is_v2 flag */
    cmp   r0, #0
    bne   1f
    ldr   r1, [r5, #SDIO_RESP1]
    ubfx  r1, r1, #0, #12
    cmp   r1, #0x1AA
    bne   .Lsd_fail_v2
    movs  r6, #1                /* SDv2 confirmed */

1:  /* 7. ACMD41 loop: wait for card power-up (bit 31 = 1) */
    mov32 r7, 1000              /* max retries */
2:  /* CMD55: APP_CMD (RCA=0) */
    movs  r0, #55
    movs  r1, #0
    movs  r2, #1
    movs  r3, #0
    bl    sd_send_cmd
    cmp   r0, #0
    bne   .Lsd_fail_acmd41

    /* ACMD41: SD_SEND_OP_COND (3.2-3.3V | HCS if SDv2) */
    movs  r0, #41
    mov32 r1, 0x00100000        /* 3.2-3.3V window */
    cmp   r6, #0
    beq   3f
    orr   r1, r1, #(1 << 30)    /* HCS = 1 */
3:  movs  r2, #1                /* short response R3 */
    movs  r3, #1                /* ignore CRC for R3 */
    bl    sd_send_cmd
    cmp   r0, #0
    bne   .Lsd_fail_acmd41

    ldr   r1, [r5, #SDIO_RESP1]
    tst   r1, #(1 << 31)        /* Card busy bit cleared (1 = ready)? */
    bne   4f
    mov32 r0, 50000
    bl    sd_delay
    subs  r7, r7, #1
    bne   2b
    mov   r0, #-3               /* ACMD41 timeout */
    pop   {r4-r8, pc}

4:  /* Check CCS (bit 30) -> SDHC/SDXC */
    movs  r2, #0
    tst   r1, #(1 << 30)
    it    ne
    movne r2, #1
    str   r2, [r4, #4]          /* sd_state.is_sdhc */

    /* 8. CMD2: ALL_SEND_CID (long R2) */
    movs  r0, #2
    movs  r1, #0
    movs  r2, #3
    movs  r3, #0
    bl    sd_send_cmd
    cmp   r0, #0
    bne   .Lsd_fail_cid

    /* 9. CMD3: SEND_RELATIVE_ADDR (short R6) */
    movs  r0, #3
    movs  r1, #0
    movs  r2, #1
    movs  r3, #0
    bl    sd_send_cmd
    cmp   r0, #0
    bne   .Lsd_fail_rca
    ldr   r8, [r5, #SDIO_RESP1]
    mov32 r1, 0xFFFF0000
    and   r8, r8, r1            /* r8 = RCA << 16 */
    str   r8, [r4, #8]          /* sd_state.rca */

    /* 10. CMD9: SEND_CSD (long R2) -> calculate sector count */
    movs  r0, #9
    mov   r1, r8
    movs  r2, #3
    movs  r3, #0
    bl    sd_send_cmd
    cmp   r0, #0
    bne   5f                    /* non-fatal if CSD fails */
    ldr   r0, [r5, #SDIO_RESP1]
    ldr   r1, [r5, #SDIO_RESP2]
    ldr   r2, [r5, #SDIO_RESP3]
    lsrs  r0, r0, #30           /* CSD_STRUCTURE */
    cmp   r0, #1
    bne   .Lcsd_v1
    /* CSD v2 (SDHC/SDXC): c_size = ((RESP2 & 0x3F) << 16) | (RESP3 >> 16) */
    and   r1, r1, #0x3F
    lsls  r1, r1, #16
    orr   r1, r1, r2, lsr #16
    adds  r1, r1, #1
    lsls  r1, r1, #10           /* sectors = (c_size + 1) * 1024 */
    str   r1, [r4, #12]
    b     5f
.Lcsd_v1:
    /* CSD v1 (SDSC) */
    ubfx  r3, r1, #16, #4       /* READ_BL_LEN */
    ubfx  r0, r1, #0, #10       /* C_SIZE[11:2] */
    lsls  r0, r0, #2
    orr   r0, r0, r2, lsr #30   /* C_SIZE[1:0] */
    adds  r0, r0, #1
    ubfx  r1, r2, #15, #3       /* C_SIZE_MULT */
    adds  r1, r1, #2
    adds  r1, r1, r3
    subs  r1, r1, #9
    lsls  r0, r0, r1
    str   r0, [r4, #12]

5:  /* 11. CMD7: SELECT_CARD (R1b) */
    movs  r0, #7
    mov   r1, r8
    movs  r2, #1
    movs  r3, #0
    bl    sd_send_cmd
    cmp   r0, #0
    bne   .Lsd_fail_sel

    /* 12. CMD16: SET_BLOCKLEN = 512 */
    movs  r0, #16
    movs  r1, #512
    movs  r2, #1
    movs  r3, #0
    bl    sd_send_cmd
    cmp   r0, #0
    bne   .Lsd_fail_blen

    /* 13. Speed up SDIO clock to 6.0 MHz (CLKDIV=6, CLKEN=1, 1-bit bus) */
    mov32 r0, (6 | (1 << 8))
    str   r0, [r5, #SDIO_CLKCR]
    mov32 r0, 10000
    bl    sd_delay

    /* Mark initialized with magic "SDOK" */
    mov32 r0, SD_INIT_MAGIC
    str   r0, [r4, #0]
    movs  r0, #0
    pop   {r4-r8, pc}

.Lsd_fail_cmd0:
    mov   r0, #-10
    pop   {r4-r8, pc}
.Lsd_fail_v2:
    mov   r0, #-11
    pop   {r4-r8, pc}
.Lsd_fail_acmd41:
    mov   r0, #-12
    pop   {r4-r8, pc}
.Lsd_fail_cid:
    mov   r0, #-13
    pop   {r4-r8, pc}
.Lsd_fail_rca:
    mov   r0, #-14
    pop   {r4-r8, pc}
.Lsd_fail_sel:
    mov   r0, #-15
    pop   {r4-r8, pc}
.Lsd_fail_blen:
    mov   r0, #-16
    pop   {r4-r8, pc}

/* ===================================================================
 * sd_read_sector ( r0 = lba, r1 = dst_buf ) -> r0 (0 = OK, neg = err)
 * =================================================================== */
    .global sd_read_sector
    .thumb_func
sd_read_sector:
    push  {r4-r7, lr}
    mov32 r4, sd_state
    ldr   r2, [r4, #0]
    mov32 r3, SD_INIT_MAGIC
    cmp   r2, r3
    beq   1f
    mov   r0, #-20              /* Not initialized */
    pop   {r4-r7, pc}

1:  ldr   r2, [r4, #4]          /* is_sdhc */
    cmp   r2, #0
    it    eq
    lsleq r0, r0, #9            /* SDSC byte address */

    mov   r6, r1                /* r6 = dst_buf */
    mov32 r5, SDIO_BASE

    /* Clear flags & arm DPSM before CMD17 (no back-to-back DCTRL write!) */
    mov32 r2, SDIO_ICR_ALL
    str   r2, [r5, #SDIO_ICR]
    mov32 r2, 0x00FFFFFF
    str   r2, [r5, #SDIO_DTIMER]
    movs  r2, #512
    str   r2, [r5, #SDIO_DLEN]
    movs  r2, #((9 << 4) | (1 << 1) | 1)  /* 512B, card->host, DTEN */
    str   r2, [r5, #SDIO_DCTRL]
    dsb

    /* Send CMD17 (READ_SINGLE_BLOCK) */
    mov   r1, r0
    movs  r0, #17
    movs  r2, #1
    movs  r3, #0
    bl    sd_send_cmd
    cmp   r0, #0
    bne   .Lrd_err_cmd

    /* Poll FIFO for 128 x 32-bit words */
    movs  r7, #128
    mov32 r3, 0x00200000        /* timeout */
.Lrd_loop:
    ldr   r2, [r5, #SDIO_STA]
    tst   r2, #((1 << 1) | (1 << 3) | (1 << 5))  /* DCRCFAIL|DTIMEOUT|RXOVERR */
    bne   .Lrd_err_data
    tst   r2, #(1 << 21)        /* RXDAVL */
    beq   2f
    ldr   r0, [r5, #SDIO_FIFO]
    str   r0, [r6], #4
    subs  r7, r7, #1
    bne   .Lrd_loop
    b     .Lrd_wait_end
2:  subs  r3, r3, #1
    bne   .Lrd_loop
    mov   r0, #-22              /* Read timeout */
    b     .Lrd_cleanup

.Lrd_wait_end:
    mov32 r3, 0x00100000
3:  ldr   r2, [r5, #SDIO_STA]
    tst   r2, #((1 << 8) | (1 << 10))  /* DATAEND | DBCKEND */
    bne   4f
    tst   r2, #((1 << 1) | (1 << 3) | (1 << 5))
    bne   .Lrd_err_data
    subs  r3, r3, #1
    bne   3b
4:  movs  r0, #0
    b     .Lrd_cleanup

.Lrd_err_cmd:
    mov   r0, #-21
    b     .Lrd_cleanup
.Lrd_err_data:
    mov   r0, #-23
.Lrd_cleanup:
    movs  r2, #0
    str   r2, [r5, #SDIO_DCTRL]
    mov32 r2, SDIO_ICR_ALL
    str   r2, [r5, #SDIO_ICR]
    pop   {r4-r7, pc}

/* ===================================================================
 * sd_write_sector ( r0 = lba, r1 = src_buf ) -> r0 (0 = OK, neg = err)
 * =================================================================== */
    .global sd_write_sector
    .thumb_func
sd_write_sector:
    push  {r4-r7, lr}
    mov32 r4, sd_state
    ldr   r2, [r4, #0]
    mov32 r3, SD_INIT_MAGIC
    cmp   r2, r3
    beq   1f
    mov   r0, #-30              /* Not initialized */
    pop   {r4-r7, pc}

1:  ldr   r2, [r4, #4]          /* is_sdhc */
    cmp   r2, #0
    it    eq
    lsleq r0, r0, #9            /* SDSC byte address */

    mov   r6, r1                /* r6 = src_buf */
    mov32 r5, SDIO_BASE

    /* Send CMD24 (WRITE_SINGLE_BLOCK) first */
    mov   r1, r0
    movs  r0, #24
    movs  r2, #1
    movs  r3, #0
    bl    sd_send_cmd
    cmp   r0, #0
    bne   .Lwr_err_cmd

    /* Arm DPSM for 512B host->card write */
    mov32 r2, SDIO_ICR_ALL
    str   r2, [r5, #SDIO_ICR]
    mov32 r2, 0x00FFFFFF
    str   r2, [r5, #SDIO_DTIMER]
    movs  r2, #512
    str   r2, [r5, #SDIO_DLEN]
    movs  r2, #((9 << 4) | (0 << 1) | 1)  /* 512B, host->card, DTEN */
    str   r2, [r5, #SDIO_DCTRL]

    /* Feed 128 x 32-bit words into FIFO */
    movs  r7, #128
    mov32 r3, 0x00200000
.Lwr_loop:
    ldr   r2, [r5, #SDIO_STA]
    tst   r2, #((1 << 1) | (1 << 3) | (1 << 4))  /* DCRCFAIL|DTIMEOUT|TXUNDERR */
    bne   .Lwr_err_data
    tst   r2, #(1 << 16)        /* TXFIFOF (full)? */
    bne   2f
    ldr   r0, [r6], #4
    str   r0, [r5, #SDIO_FIFO]
    subs  r7, r7, #1
    bne   .Lwr_loop
    b     .Lwr_wait_end
2:  subs  r3, r3, #1
    bne   .Lwr_loop
    mov   r0, #-32              /* Write timeout */
    b     .Lwr_cleanup

.Lwr_wait_end:
    mov32 r3, 0x00400000
3:  ldr   r2, [r5, #SDIO_STA]
    tst   r2, #((1 << 8) | (1 << 10))  /* DATAEND | DBCKEND */
    bne   4f
    tst   r2, #((1 << 1) | (1 << 3) | (1 << 4))
    bne   .Lwr_err_data
    subs  r3, r3, #1
    bne   3b
    mov   r0, #-32
    b     .Lwr_cleanup

4:  /* Clear DPSM & wait for card to finish internal programming via CMD13 */
    movs  r2, #0
    str   r2, [r5, #SDIO_DCTRL]
    mov32 r2, SDIO_ICR_ALL
    str   r2, [r5, #SDIO_ICR]

    mov32 r7, 2000
5:  movs  r0, #13               /* CMD13: SEND_STATUS */
    ldr   r1, [r4, #8]          /* RCA << 16 */
    movs  r2, #1
    movs  r3, #0
    bl    sd_send_cmd
    cmp   r0, #0
    bne   .Lwr_err_busy
    ldr   r1, [r5, #SDIO_RESP1]
    ubfx  r1, r1, #9, #4        /* CURRENT_STATE */
    cmp   r1, #4                /* 4 = TRAN (ready) */
    beq   6f
    mov32 r0, 20000
    bl    sd_delay
    subs  r7, r7, #1
    bne   5b
    mov   r0, #-34              /* Card busy timeout */
    pop   {r4-r7, pc}

6:  movs  r0, #0
    pop   {r4-r7, pc}

.Lwr_err_cmd:
    mov   r0, #-31
    b     .Lwr_cleanup
.Lwr_err_data:
    mov   r0, #-33
    b     .Lwr_cleanup
.Lwr_err_busy:
    mov   r0, #-34
.Lwr_cleanup:
    movs  r2, #0
    str   r2, [r5, #SDIO_DCTRL]
    mov32 r2, SDIO_ICR_ALL
    str   r2, [r5, #SDIO_ICR]
    pop   {r4-r7, pc}
