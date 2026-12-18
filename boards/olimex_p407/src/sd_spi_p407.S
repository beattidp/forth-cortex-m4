/* sd_spi_p407.S -- Pure-Assembly STM32F407 SPI3 SDHC/SDXC Driver (Olimex STM32-P407)
 *
 * Implements the shared 4-function SD HAL contract for forth_sd.inc / forth_block.inc:
 *   sd_init()                     -> r0 (0 = OK, negative = error)
 *   sd_read_sector(r0=lba, r1=dst)-> r0 (0 = OK, negative = error)
 *   sd_write_sector(r0=lba,r1=src)-> r0 (0 = OK, negative = error)
 *   sd_get_info(r0=out_struct)    -> r0 (0 = initialized, -1 = not init)
 *
 * Olimex STM32-P407 Factory SPI3 Pinout (Schematic Page 28, R29-R32 = 0R):
 *   PD2  = SD_CS    (GPIO Output, active LOW)
 *   PC10 = SPI3_SCK (AF6)
 *   PC11 = SPI3_MISO(AF6, Pull-Up)
 *   PC12 = SPI3_MOSI(AF6)
 *   SPI3 Base = 0x40003C00 (APB1 = 42 MHz)
 */

    .syntax unified
    .thumb
    .cpu cortex-m4

    .macro mov32 reg, val
        movw \reg, #:lower16:\val
        movt \reg, #:upper16:\val
    .endm

    /* Peripheral Base Addresses */
    .equ RCC_AHB1ENR,  0x40023830
    .equ RCC_APB1ENR,  0x40023840

    .equ GPIOC_BASE,   0x40020800
    .equ GPIOD_BASE,   0x40020C00
    .equ GPIO_MODER,   0x00
    .equ GPIO_OSPEEDR, 0x08
    .equ GPIO_PUPDR,   0x0C
    .equ GPIO_BSRR,    0x18
    .equ GPIO_AFRH,    0x24

    .equ SPI3_BASE,    0x40003C00
    .equ SPI_CR1,      0x00
    .equ SPI_SR,       0x08
    .equ SPI_DR,       0x0C

    /* SPI3 CR1: MSTR(2) | SPE(6) | SSI(8) | SSM(9) = 0x0344 */
    .equ SPI_CR1_SLOW, 0x0374          /* BR=110 (/128 -> 328 kHz @ 42 MHz APB1) */
    .equ SPI_CR1_FAST, 0x0354          /* BR=010 (/8   -> 5.25 MHz @ 42 MHz APB1) */

    .equ SD_INIT_MAGIC, 0x53444F4B     /* "SDOK" */

    .section .bss.sd_spi_state, "aw", %nobits
    .balign 4
sd_state:
    .space 16                          /* +0: magic, +4: is_sdhc, +8: rca, +12: sectors */

    .text

/* ===================================================================
 * Low-Level SPI3 & CS Helpers
 * =================================================================== */

/* spi3_cs_high: Deselect SD card (PD2 = 1) + 1 trailing clock byte */
spi3_cs_high:
        push  {r1, lr}
        mov32 r1, GPIOD_BASE
        movs  r0, #(1 << 2)
        str   r0, [r1, #GPIO_BSRR]
        movs  r0, #0xFF
        bl    spi3_xfer
        pop   {r1, pc}

/* spi3_cs_low: Select SD card (PD2 = 0) and wait until MISO ready (0xFF) */
spi3_cs_low:
        push  {r1, r2, lr}
        mov32 r1, GPIOD_BASE
        movs  r0, #(1 << 18)
        str   r0, [r1, #GPIO_BSRR]
        mov32 r2, 50000
1:      movs  r0, #0xFF
        bl    spi3_xfer
        cmp   r0, #0xFF
        beq   2f
        subs  r2, r2, #1
        bne   1b
2:      pop   {r1, r2, pc}

/* spi3_xfer ( r0 = tx_byte ) -> r0 = rx_byte (clobbers r1, r2) */
spi3_xfer:
        mov32 r1, SPI3_BASE
1:      ldr   r2, [r1, #SPI_SR]
        tst   r2, #2                    /* TXE */
        beq   1b
        strb  r0, [r1, #SPI_DR]
2:      ldr   r2, [r1, #SPI_SR]
        tst   r2, #1                    /* RXNE */
        beq   2b
        ldrb  r0, [r1, #SPI_DR]
        bx    lr

/* sd_spi_cmd ( r0 = cmd_idx, r1 = arg, r2 = crc ) -> r0 = R1 byte
 * Assumes CS is already LOW.
 */
sd_spi_cmd:
        push  {r4-r6, lr}
        mov   r4, r0
        mov   r5, r1
        mov   r6, r2
        /* 1 dummy byte before command */
        movs  r0, #0xFF
        bl    spi3_xfer
        /* Command byte: 0x40 | cmd_idx */
        orr   r0, r4, #0x40
        bl    spi3_xfer
        /* 4-byte big-endian argument */
        lsrs  r0, r5, #24
        bl    spi3_xfer
        lsrs  r0, r5, #16
        and   r0, r0, #0xFF
        bl    spi3_xfer
        lsrs  r0, r5, #8
        and   r0, r0, #0xFF
        bl    spi3_xfer
        and   r0, r5, #0xFF
        bl    spi3_xfer
        /* CRC7 + stop bit */
        mov   r0, r6
        bl    spi3_xfer
        /* Poll up to 16 bytes for R1 (bit 7 == 0) */
        movs  r4, #16
1:      movs  r0, #0xFF
        bl    spi3_xfer
        tst   r0, #0x80
        beq   2f
        subs  r4, r4, #1
        bne   1b
2:      pop   {r4-r6, pc}

sd_delay:
        subs  r0, r0, #1
        bne   sd_delay
        bx    lr

/* ===================================================================
 * sd_get_info () -> r0 (&sd_state: [magic, is_sdhc, rca, sectors])
 * Invalidates stale magic after warm reset if SPI3EN is clear.
 * =================================================================== */
    .global sd_get_info
    .thumb_func
sd_get_info:
        ldr   r0, =sd_state
        mov32 r1, RCC_APB1ENR
        ldr   r2, [r1]
        tst   r2, #(1 << 15)            /* SPI3EN set? */
        bne   1f
        movs  r2, #0
        str   r2, [r0, #0]
1:      bx    lr

/* ===================================================================
 * sd_init () -> r0 (0 = OK, negative = error)
 * =================================================================== */
    .global sd_init
    .thumb_func
sd_init:
        push  {r4-r8, lr}

        /* Clear sd_state */
        ldr   r4, =sd_state
        movs  r0, #0
        str   r0, [r4, #0]
        str   r0, [r4, #4]
        str   r0, [r4, #8]
        str   r0, [r4, #12]

        /* 1. Enable GPIOC, GPIOD, and SPI3 clocks */
        mov32 r1, RCC_AHB1ENR
        ldr   r0, [r1]
        orr   r0, r0, #(1 << 2)         /* GPIOCEN */
        orr   r0, r0, #(1 << 3)         /* GPIODEN */
        str   r0, [r1]

        mov32 r1, RCC_APB1ENR
        ldr   r0, [r1]
        orr   r0, r0, #(1 << 15)        /* SPI3EN */
        str   r0, [r1]
        dsb

        /* 2. Configure PC10 (SCK), PC11 (MISO), PC12 (MOSI) as AF6 */
        mov32 r1, GPIOC_BASE
        ldr   r0, [r1, #GPIO_MODER]
        mov32 r2, 0x03F00000            /* mask pins 10, 11, 12 */
        bic   r0, r0, r2
        mov32 r2, 0x02A00000            /* AF (10) on pins 10, 11, 12 */
        orr   r0, r0, r2
        str   r0, [r1, #GPIO_MODER]

        ldr   r0, [r1, #GPIO_OSPEEDR]
        mov32 r2, 0x03F00000
        bic   r0, r0, r2
        mov32 r2, 0x02A00000            /* Fast speed on pins 10, 11, 12 */
        orr   r0, r0, r2
        str   r0, [r1, #GPIO_OSPEEDR]

        ldr   r0, [r1, #GPIO_PUPDR]
        mov32 r2, 0x03F00000
        bic   r0, r0, r2
        mov32 r2, 0x00400000            /* Pull-Up (01) on PC11 (MISO) */
        orr   r0, r0, r2
        str   r0, [r1, #GPIO_PUPDR]

        ldr   r0, [r1, #GPIO_AFRH]
        mov32 r2, 0x000FFF00            /* mask pins 10, 11, 12 */
        bic   r0, r0, r2
        mov32 r2, 0x00066600            /* AF6 (SPI3) on pins 10, 11, 12 */
        orr   r0, r0, r2
        str   r0, [r1, #GPIO_AFRH]

        /* 3. Configure PD2 (SD_CS) as push-pull output, initially HIGH */
        mov32 r1, GPIOD_BASE
        movs  r0, #(1 << 2)
        str   r0, [r1, #GPIO_BSRR]      /* CS = HIGH before enabling output */
        ldr   r0, [r1, #GPIO_MODER]
        bic   r0, r0, #(3 << 4)
        orr   r0, r0, #(1 << 4)         /* Output */
        str   r0, [r1, #GPIO_MODER]
        ldr   r0, [r1, #GPIO_OSPEEDR]
        bic   r0, r0, #(3 << 4)
        orr   r0, r0, #(2 << 4)         /* Fast */
        str   r0, [r1, #GPIO_OSPEEDR]

        /* 4. Configure SPI3 in slow init mode (~328 kHz) */
        mov32 r1, SPI3_BASE
        movs  r0, #0
        str   r0, [r1, #SPI_CR1]
        mov32 r0, SPI_CR1_SLOW
        str   r0, [r1, #SPI_CR1]

        /* 5. Power-up clocks: CS HIGH, send 16 x 0xFF (128 clocks >= 74) */
        movs  r5, #16
1:      movs  r0, #0xFF
        bl    spi3_xfer
        subs  r5, r5, #1
        bne   1b

        /* 6. CMD0: GO_IDLE_STATE -> expect R1 = 0x01 */
        movs  r5, #10                   /* retry CMD0 up to 10 times */
2:      bl    spi3_cs_low
        movs  r0, #0
        movs  r1, #0
        movs  r2, #0x95
        bl    sd_spi_cmd
        mov   r6, r0
        bl    spi3_cs_high
        cmp   r6, #0x01
        beq   3f
        mov32 r0, 20000
        bl    sd_delay
        subs  r5, r5, #1
        bne   2b
        mov   r0, #-10                  /* CMD0 failed */
        pop   {r4-r8, pc}

3:      /* 7. CMD8: SEND_IF_COND (0x1AA, CRC=0x87) -> check SDv2 */
        bl    spi3_cs_low
        movs  r0, #8
        mov32 r1, 0x000001AA
        movs  r2, #0x87
        bl    sd_spi_cmd
        movs  r6, #0                    /* r6 = is_v2 */
        cmp   r0, #0x01
        bne   4f
        /* Read 4-byte R7 response */
        movs  r0, #0xFF
        bl    spi3_xfer
        movs  r0, #0xFF
        bl    spi3_xfer
        movs  r0, #0xFF
        bl    spi3_xfer
        mov   r7, r0                    /* byte 2: voltage accepted */
        movs  r0, #0xFF
        bl    spi3_xfer
        mov   r8, r0                    /* byte 3: check pattern 0xAA */
        bl    spi3_cs_high
        and   r7, r7, #0x0F
        cmp   r7, #0x01
        bne   .Lfail_v2
        cmp   r8, #0xAA
        bne   .Lfail_v2
        movs  r6, #1                    /* SDv2 confirmed */
        b     5f
4:      bl    spi3_cs_high

5:      /* 8. ACMD41 loop: wait for R1 == 0x00 */
        mov32 r7, 2000
6:      bl    spi3_cs_low
        movs  r0, #55
        movs  r1, #0
        movs  r2, #0x65
        bl    sd_spi_cmd
        mov   r8, r0                    /* save CMD55 R1 before cs_high clobbers r0 */
        bl    spi3_cs_high
        cmp   r8, #0x01
        bhi   .Lfail_acmd41

        bl    spi3_cs_low
        movs  r0, #41
        movs  r1, #0
        cmp   r6, #0
        it    ne
        movne r1, #0x40000000           /* HCS = 1 for SDv2 */
        movs  r2, #0x77
        bl    sd_spi_cmd
        mov   r8, r0
        bl    spi3_cs_high
        cmp   r8, #0x00
        beq   7f
        mov32 r0, 20000
        bl    sd_delay
        subs  r7, r7, #1
        bne   6b
        mov   r0, #-3                   /* ACMD41 timeout */
        pop   {r4-r8, pc}

7:      /* 9. CMD58: READ_OCR -> check CCS (bit 30) */
        bl    spi3_cs_low
        movs  r0, #58
        movs  r1, #0
        movs  r2, #0xFD
        bl    sd_spi_cmd
        cmp   r0, #0x00
        bne   .Lfail_ocr
        movs  r0, #0xFF
        bl    spi3_xfer
        mov   r7, r0                    /* OCR[31:24]: bit 6 = CCS */
        movs  r0, #0xFF
        bl    spi3_xfer
        movs  r0, #0xFF
        bl    spi3_xfer
        movs  r0, #0xFF
        bl    spi3_xfer
        bl    spi3_cs_high

        movs  r0, #0
        tst   r7, #0x40                 /* CCS bit */
        it    ne
        movne r0, #1
        str   r0, [r4, #4]              /* sd_state.is_sdhc */

        /* 10. CMD9: SEND_CSD -> read 16 bytes on stack to compute sector count */
        sub   sp, sp, #20
        bl    spi3_cs_low
        movs  r0, #9
        movs  r1, #0
        movs  r2, #0xAF
        bl    sd_spi_cmd
        cmp   r0, #0x00
        bne   .Lcsd_done
        mov32 r7, 50000
8:      movs  r0, #0xFF
        bl    spi3_xfer
        cmp   r0, #0xFE
        beq   9f
        subs  r7, r7, #1
        bne   8b
        b     .Lcsd_done
9:      movs  r7, #0
10:     movs  r0, #0xFF
        bl    spi3_xfer
        strb  r0, [sp, r7]
        adds  r7, r7, #1
        cmp   r7, #16
        blo   10b
        /* Discard 2 CRC bytes */
        movs  r0, #0xFF
        bl    spi3_xfer
        movs  r0, #0xFF
        bl    spi3_xfer
        bl    spi3_cs_high

        /* Parse CSD_STRUCTURE (bits 127:126 = sp[0] >> 6) */
        ldrb  r0, [sp, #0]
        lsrs  r0, r0, #6
        cmp   r0, #1
        bne   .Lcsd_v1
        /* CSD v2.0 (SDHC/SDXC): C_SIZE = ((sp[7]&0x3F)<<16) | (sp[8]<<8) | sp[9] */
        ldrb  r1, [sp, #7]
        and   r1, r1, #0x3F
        ldrb  r2, [sp, #8]
        ldrb  r3, [sp, #9]
        orr   r1, r2, r1, lsl #8
        orr   r1, r3, r1, lsl #8
        adds  r1, r1, #1
        lsls  r1, r1, #10               /* * 1024 sectors */
        str   r1, [r4, #12]
        b     .Lcsd_end
.Lcsd_v1:
        /* CSD v1.0 (SDSC): READ_BL_LEN = sp[5]&0x0F */
        ldrb  r3, [sp, #5]
        and   r3, r3, #0x0F
        ldrb  r0, [sp, #6]
        and   r0, r0, #0x03
        ldrb  r1, [sp, #7]
        ldrb  r2, [sp, #8]
        lsls  r0, r0, #10
        orr   r0, r0, r1, lsl #2
        orr   r0, r0, r2, lsr #6        /* C_SIZE */
        adds  r0, r0, #1
        ldrb  r1, [sp, #9]
        and   r1, r1, #0x03
        ldrb  r2, [sp, #10]
        lsls  r1, r1, #1
        orr   r1, r1, r2, lsr #7        /* C_SIZE_MULT */
        adds  r1, r1, #2
        adds  r1, r1, r3
        subs  r1, r1, #9
        lsls  r0, r0, r1
        str   r0, [r4, #12]
        b     .Lcsd_end
.Lcsd_done:
        bl    spi3_cs_high
.Lcsd_end:
        add   sp, sp, #20

        /* 11. CMD16: SET_BLOCKLEN = 512 */
        bl    spi3_cs_low
        movs  r0, #16
        movs  r1, #512
        movs  r2, #0xFF
        bl    sd_spi_cmd
        bl    spi3_cs_high

        /* 12. Switch SPI3 to fast data clock (5.25 MHz) */
        mov32 r1, SPI3_BASE
        mov32 r0, SPI_CR1_FAST
        str   r0, [r1, #SPI_CR1]

        /* Mark initialized with "SDOK" */
        mov32 r0, SD_INIT_MAGIC
        str   r0, [r4, #0]
        movs  r0, #0
        pop   {r4-r8, pc}

.Lfail_v2:
        mov   r0, #-11
        pop   {r4-r8, pc}
.Lfail_acmd41:
        mov   r0, #-12
        pop   {r4-r8, pc}
.Lfail_ocr:
        bl    spi3_cs_high
        mov   r0, #-13
        pop   {r4-r8, pc}

/* ===================================================================
 * sd_read_sector ( r0 = lba, r1 = dst_buf ) -> r0 (0 = OK, neg = err)
 * =================================================================== */
    .global sd_read_sector
    .thumb_func
sd_read_sector:
        push  {r4-r7, lr}
        mov   r5, r0                    /* lba */
        mov   r6, r1                    /* dst_buf */

        ldr   r4, =sd_state
        ldr   r0, [r4, #0]
        mov32 r1, SD_INIT_MAGIC
        cmp   r0, r1
        bne   .Lrd_noinit

        ldr   r0, [r4, #4]              /* is_sdhc */
        cmp   r0, #0
        it    eq
        lsleq r5, r5, #9                /* SDSC byte address */

        bl    spi3_cs_low
        movs  r0, #17                   /* CMD17: READ_SINGLE_BLOCK */
        mov   r1, r5
        movs  r2, #0xFF
        bl    sd_spi_cmd
        cmp   r0, #0x00
        bne   .Lrd_err_cmd

        /* Wait for data token 0xFE */
        mov32 r7, 100000
1:      movs  r0, #0xFF
        bl    spi3_xfer
        cmp   r0, #0xFE
        beq   2f
        subs  r7, r7, #1
        bne   1b
        b     .Lrd_err_tok

2:      /* Read 512 bytes */
        movs  r7, #0
3:      movs  r0, #0xFF
        bl    spi3_xfer
        strb  r0, [r6, r7]
        adds  r7, r7, #1
        cmp   r7, #512
        blo   3b

        /* Discard 2 CRC bytes */
        movs  r0, #0xFF
        bl    spi3_xfer
        movs  r0, #0xFF
        bl    spi3_xfer
        bl    spi3_cs_high
        movs  r0, #0
        pop   {r4-r7, pc}

.Lrd_noinit:
        mov   r0, #-20
        pop   {r4-r7, pc}
.Lrd_err_cmd:
        bl    spi3_cs_high
        mov   r0, #-21
        pop   {r4-r7, pc}
.Lrd_err_tok:
        bl    spi3_cs_high
        mov   r0, #-22
        pop   {r4-r7, pc}

/* ===================================================================
 * sd_write_sector ( r0 = lba, r1 = src_buf ) -> r0 (0 = OK, neg = err)
 * =================================================================== */
    .global sd_write_sector
    .thumb_func
sd_write_sector:
        push  {r4-r7, lr}
        mov   r5, r0                    /* lba */
        mov   r6, r1                    /* src_buf */

        ldr   r4, =sd_state
        ldr   r0, [r4, #0]
        mov32 r1, SD_INIT_MAGIC
        cmp   r0, r1
        bne   .Lwr_noinit

        ldr   r0, [r4, #4]
        cmp   r0, #0
        it    eq
        lsleq r5, r5, #9

        bl    spi3_cs_low
        movs  r0, #24                   /* CMD24: WRITE_BLOCK */
        mov   r1, r5
        movs  r2, #0xFF
        bl    sd_spi_cmd
        cmp   r0, #0x00
        bne   .Lwr_err_cmd

        /* 1 dummy byte + data start token 0xFE */
        movs  r0, #0xFF
        bl    spi3_xfer
        movs  r0, #0xFE
        bl    spi3_xfer

        /* Send 512 bytes */
        movs  r7, #0
1:      ldrb  r0, [r6, r7]
        bl    spi3_xfer
        adds  r7, r7, #1
        cmp   r7, #512
        blo   1b

        /* 2 dummy CRC bytes */
        movs  r0, #0xFF
        bl    spi3_xfer
        movs  r0, #0xFF
        bl    spi3_xfer

        /* Data response token: (resp & 0x1F) == 0x05 (accepted) */
        movs  r0, #0xFF
        bl    spi3_xfer
        and   r0, r0, #0x1F
        cmp   r0, #0x05
        bne   .Lwr_err_data

        /* Wait for busy (MISO == 0x00) to finish */
        mov32 r7, 250000
2:      movs  r0, #0xFF
        bl    spi3_xfer
        cmp   r0, #0x00
        bne   3f
        subs  r7, r7, #1
        bne   2b
        b     .Lwr_err_busy

3:      bl    spi3_cs_high
        movs  r0, #0
        pop   {r4-r7, pc}

.Lwr_noinit:
        mov   r0, #-30
        pop   {r4-r7, pc}
.Lwr_err_cmd:
        bl    spi3_cs_high
        mov   r0, #-31
        pop   {r4-r7, pc}
.Lwr_err_data:
        bl    spi3_cs_high
        mov   r0, #-32
        pop   {r4-r7, pc}
.Lwr_err_busy:
        bl    spi3_cs_high
        mov   r0, #-33
        pop   {r4-r7, pc}

    .ltorg
