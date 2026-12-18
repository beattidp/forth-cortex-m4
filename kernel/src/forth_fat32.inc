/* forth_fat32.inc -- Pure-Assembly FAT32 Filesystem Engine over SD HAL
 *
 * Works identically on Olimex STM32-E407 (SDIO) and Olimex STM32-P407 (SPI3)
 * via sd_init / sd_read_sector / sd_write_sector / sd_get_info.
 *
 * Dedicated 4 KB SRAM Workspace (0x2001D000 .. 0x2001DFFF, top 4 KB of VDP):
 *   0x2001D000 (64 B)  : fat_vol (mounted volume geometry & FAT cache tag)
 *   0x2001D040 (192 B) : fat_fds (4 open file descriptors x 48 B, fid = 1..4)
 *   0x2001D100 (512 B) : fat_sec_buf (data/directory sector buffer)
 *   0x2001D300 (512 B) : fat_tbl_buf (cached FAT sector buffer)
 *   0x2001D500 (256 B) : file_line_buf (REFILL / INCLUDE-FILE line buffer)
 *   0x2001D600 (512 B) : req_list (16 x 32 B REQUIRED filename table)
 */

    .equ FAT_VOL,       0x2001D000
    .equ FAT_FDS,       0x2001D040
    .equ FAT_SEC_BUF,   0x2001D100
    .equ FAT_TBL_BUF,   0x2001D300
    .equ FILE_LINE_BUF, 0x2001D500
    .equ FILE_REQ_LIST, 0x2001D600

    .equ FAT_MAGIC,     0x32335446      /* "FT32" */
    .equ SD_OK_MAGIC,   0x53444F4B      /* "SDOK" */

    /* fat_vol field offsets */
    .equ FV_MAGIC,      0
    .equ FV_PART_LBA,   4
    .equ FV_FAT_LBA,    8
    .equ FV_DATA_LBA,   12
    .equ FV_ROOT_CLUS,  16
    .equ FV_SPC,        20              /* sectors per cluster */
    .equ FV_FAT_SIZE,   24              /* sectors per FAT */
    .equ FV_NUM_FATS,   28
    .equ FV_TOTAL_CLUS, 32
    .equ FV_CACHE_LBA,  36              /* LBA currently in FAT_TBL_BUF (-1 = none) */

    /* fat_fd field offsets (48 bytes per FD, 4 FDs: fid = 1..4) */
    .equ FD_SIZE_BYTES, 48
    .equ FD_FLAGS,      0               /* b0=open, b1=read, b2=write, b3=bin, b4=dirty */
    .equ FD_FIRST_CLUS, 4
    .equ FD_CUR_CLUS,   8
    .equ FD_CUR_CIDX,   12
    .equ FD_POS,        16
    .equ FD_SIZE,       20
    .equ FD_DIR_LBA,    24
    .equ FD_DIR_OFF,    28
    .equ FD_NAME83,     32              /* 11 bytes + 5 pad */

    .section .bss.fat_state, "aw", %nobits
    .balign 4
fat_inited:
    .space 4
    .text

/* fat_ensure_reset: clear SRAM workspace once after cold/warm reset */
fat_ensure_reset:
        ldr   r0, =fat_inited
        ldr   r1, [r0]
        cmp   r1, #0
        bne   2f
        movs  r1, #1
        str   r1, [r0]
        mov32 r0, FAT_VOL
        movs  r1, #0
        mov32 r2, 0x800                 /* clear 2 KB (vol + fds + bufs + req_list) */
1:      str   r1, [r0], #4
        subs  r2, r2, #4
        bne   1b
        mov32 r0, FAT_VOL
        mvn   r1, #0
        str   r1, [r0, #FV_CACHE_LBA]
2:      bx    lr

/* fat_zero_sec ( r0 = buf_addr ): zero 512 bytes */
fat_zero_sec:
        movs  r1, #0
        movs  r2, #128
1:      str   r1, [r0], #4
        subs  r2, r2, #1
        bne   1b
        bx    lr

/* fat_check_bpb ( r0 = buf_addr ) -> r0 (1 = valid FAT32 BPB, 0 = not) */
fat_check_bpb:
        /* Check 0x55AA at +510 */
        ldrb  r1, [r0, #510]
        cmp   r1, #0x55
        bne   9f
        ldrb  r1, [r0, #511]
        cmp   r1, #0xAA
        bne   9f
        /* BytesPerSec (offset 11, unaligned u16) == 512 */
        ldrb  r1, [r0, #11]
        ldrb  r2, [r0, #12]
        orr   r1, r1, r2, lsl #8
        cmp   r1, #512
        bne   9f
        /* SecPerClus (offset 13) != 0 */
        ldrb  r1, [r0, #13]
        cmp   r1, #0
        beq   9f
        /* FATSz16 (offset 22) == 0 and FATSz32 (offset 36) != 0 */
        ldrh  r1, [r0, #22]
        cmp   r1, #0
        bne   9f
        ldr   r1, [r0, #36]
        cmp   r1, #0
        beq   9f
        /* RootClus (offset 44) >= 2 */
        ldr   r1, [r0, #44]
        cmp   r1, #2
        blo   9f
        movs  r0, #1
        bx    lr
9:      movs  r0, #0
        bx    lr

/* ===================================================================
 * fat_mount () -> r0 (0 = OK, negative = error)
 * =================================================================== */
fat_mount:
        push  {r4-r8, lr}
        bl    fat_ensure_reset

        /* Ensure SD card is initialized */
        bl    sd_get_info
        cmp   r0, #0
        beq   .Lfm_nosd
        ldr   r1, [r0, #0]
        mov32 r2, SD_OK_MAGIC
        cmp   r1, r2
        beq   1f
        bl    sd_init
        cmp   r0, #0
        bne   .Lfm_err
1:      /* Read LBA 0 into FAT_SEC_BUF */
        movs  r0, #0
        mov32 r1, FAT_SEC_BUF
        bl    sd_read_sector
        cmp   r0, #0
        bne   .Lfm_err

        /* Case A: Superfloppy FAT32 directly at LBA 0 */
        mov32 r0, FAT_SEC_BUF
        bl    fat_check_bpb
        cmp   r0, #1
        bne   2f
        movs  r4, #0                    /* part_lba = 0 */
        b     .Lfm_parse_bpb

2:      /* Case B: MBR partition table (check 0x0B / 0x0C FAT32) */
        mov32 r5, FAT_SEC_BUF + 446
        movs  r6, #4
        movs  r7, #0                    /* GPT flag */
3:      ldrb  r0, [r5, #4]              /* partition type */
        cmp   r0, #0x0B
        beq   .Lfm_mbr_hit
        cmp   r0, #0x0C
        beq   .Lfm_mbr_hit
        cmp   r0, #0xEE
        it    eq
        moveq r7, #1
        adds  r5, r5, #16
        subs  r6, r6, #1
        bne   3b

        /* Case C: GPT (read LBA 2 and test first 4 entries) */
        cmp   r7, #0
        beq   .Lfm_nofat
        movs  r0, #2
        mov32 r1, FAT_TBL_BUF           /* use FAT_TBL_BUF temporarily */
        bl    sd_read_sector
        cmp   r0, #0
        bne   .Lfm_err
        mov32 r5, FAT_TBL_BUF
        movs  r6, #4
4:      ldr   r4, [r5, #32]             /* starting LBA (low 32) */
        cmp   r4, #0
        beq   5f
        mov   r0, r4
        mov32 r1, FAT_SEC_BUF
        bl    sd_read_sector
        cmp   r0, #0
        bne   5f
        mov32 r0, FAT_SEC_BUF
        bl    fat_check_bpb
        cmp   r0, #1
        beq   .Lfm_parse_bpb
5:      adds  r5, r5, #128
        subs  r6, r6, #1
        bne   4b
        b     .Lfm_nofat

.Lfm_mbr_hit:
        /* Unaligned u32 start_lba at r5 + 8 */
        ldrb  r0, [r5, #8]
        ldrb  r1, [r5, #9]
        ldrb  r2, [r5, #10]
        ldrb  r3, [r5, #11]
        orr   r4, r0, r1, lsl #8
        orr   r4, r4, r2, lsl #16
        orr   r4, r4, r3, lsl #24       /* r4 = part_lba */
        mov   r0, r4
        mov32 r1, FAT_SEC_BUF
        bl    sd_read_sector
        cmp   r0, #0
        bne   .Lfm_err
        mov32 r0, FAT_SEC_BUF
        bl    fat_check_bpb
        cmp   r0, #1
        bne   .Lfm_nofat

.Lfm_parse_bpb:
        mov32 r5, FAT_SEC_BUF
        mov32 r6, FAT_VOL
        str   r4, [r6, #FV_PART_LBA]
        ldrb  r0, [r5, #13]             /* SecPerClus */
        str   r0, [r6, #FV_SPC]
        ldrh  r1, [r5, #14]             /* RsvdSecCnt */
        adds  r1, r1, r4                /* fat_lba = part_lba + RsvdSecCnt */
        str   r1, [r6, #FV_FAT_LBA]
        ldrb  r2, [r5, #16]             /* NumFATs */
        str   r2, [r6, #FV_NUM_FATS]
        ldr   r3, [r5, #36]             /* FATSz32 */
        str   r3, [r6, #FV_FAT_SIZE]
        mla   r7, r2, r3, r1            /* data_lba = fat_lba + NumFATs * FATSz32 */
        str   r7, [r6, #FV_DATA_LBA]
        ldr   r8, [r5, #44]             /* RootClus */
        str   r8, [r6, #FV_ROOT_CLUS]
        ldr   r8, [r5, #32]             /* TotSec32 */
        subs  r1, r7, r4                /* data offset in partition */
        subs  r8, r8, r1                /* data sectors */
        udiv  r8, r8, r0                /* total_clusters */
        str   r8, [r6, #FV_TOTAL_CLUS]
        mvn   r0, #0
        str   r0, [r6, #FV_CACHE_LBA]
        mov32 r0, FAT_MAGIC
        str   r0, [r6, #FV_MAGIC]
        movs  r0, #0
        pop   {r4-r8, pc}

.Lfm_nosd:
        mov   r0, #-37
        pop   {r4-r8, pc}
.Lfm_nofat:
        mov   r0, #-38
        pop   {r4-r8, pc}
.Lfm_err:
        pop   {r4-r8, pc}

/* fat_ensure_mounted () -> r0 (0 = mounted, neg = err) */
fat_ensure_mounted:
        push  {lr}
        bl    fat_ensure_reset
        mov32 r0, FAT_VOL
        ldr   r1, [r0, #FV_MAGIC]
        mov32 r2, FAT_MAGIC
        cmp   r1, r2
        beq   1f
        bl    fat_mount
        pop   {pc}
1:      movs  r0, #0
        pop   {pc}

/* ===================================================================
 * fat_format () -> r0 (0 = OK, neg = err)
 * Formats SD card with clean MBR + FAT32 partition starting at LBA 2048.
 * =================================================================== */
fat_format:
        push  {r4-r10, lr}
        bl    fat_ensure_reset

        /* Initialize SD and get total sectors */
        bl    sd_init
        cmp   r0, #0
        bne   .Lff_err
        bl    sd_get_info
        cmp   r0, #0
        beq   .Lff_err
        ldr   r4, [r0, #12]             /* r4 = total_sectors */
        mov32 r1, 65536
        cmp   r4, r1
        blo   .Lff_err                  /* card too small (< 32 MB) */

        /* part_lba = 2048, part_sec = total_sectors - 2048 */
        mov   r5, #2048                 /* r5 = part_lba */
        subs  r6, r4, r5                /* r6 = part_sec */

        /* Choose SecPerClus: 64 (>= 8GB) else 8 (< 8GB) */
        movs  r7, #8
        mov32 r0, 0x1000000
        cmp   r6, r0
        it    hs
        movhs r7, #64                   /* r7 = spc */

        /* fat_size = (part_sec / spc + 127) / 128 (minimum 32 sectors) */
        udiv  r8, r6, r7                /* approx clusters */
        adds  r8, r8, #127
        lsrs  r8, r8, #7                /* r8 = fat_size_sec */
        cmp   r8, #32
        it    lo
        movlo r8, #32

        /* 1. Write MBR at LBA 0 */
        mov32 r0, FAT_SEC_BUF
        bl    fat_zero_sec
        mov32 r9, FAT_SEC_BUF
        /* Partition 1 entry at +446 */
        movs  r0, #0x0C                 /* FAT32 LBA */
        strb  r0, [r9, #446 + 4]
        /* start_lba = 2048 (unaligned u32 at 446+8 = 454) */
        strb  r5, [r9, #454]
        lsrs  r0, r5, #8
        strb  r0, [r9, #455]
        lsrs  r0, r5, #16
        strb  r0, [r9, #456]
        lsrs  r0, r5, #24
        strb  r0, [r9, #457]
        /* len = part_sec (at 458) */
        strb  r6, [r9, #458]
        lsrs  r0, r6, #8
        strb  r0, [r9, #459]
        lsrs  r0, r6, #16
        strb  r0, [r9, #460]
        lsrs  r0, r6, #24
        strb  r0, [r9, #461]
        movs  r0, #0x55
        strb  r0, [r9, #510]
        movs  r0, #0xAA
        strb  r0, [r9, #511]
        movs  r0, #0
        mov   r1, r9
        bl    sd_write_sector
        cmp   r0, #0
        bne   .Lff_err

        /* 2. Build FAT32 BPB at LBA 2048 (and backup at 2054) */
        mov   r0, r9
        bl    fat_zero_sec
        movs  r0, #0xEB
        strb  r0, [r9, #0]
        movs  r0, #0x58
        strb  r0, [r9, #1]
        movs  r0, #0x90
        strb  r0, [r9, #2]
        /* OEM "FORTHM4 " */
        mov32 r0, 0x54524F46            /* "FORT" */
        str   r0, [r9, #3]
        mov32 r0, 0x20344D48            /* "HM4 " */
        str   r0, [r9, #7]
        /* BytesPerSec = 512 (at 11..12) */
        movs  r0, #0
        strb  r0, [r9, #11]
        movs  r0, #2
        strb  r0, [r9, #12]
        /* SecPerClus */
        strb  r7, [r9, #13]
        /* RsvdSecCnt = 32 */
        movs  r0, #32
        strh  r0, [r9, #14]
        /* NumFATs = 2 */
        movs  r0, #2
        strb  r0, [r9, #16]
        /* Media = 0xF8 */
        movs  r0, #0xF8
        strb  r0, [r9, #21]
        /* SecPerTrk = 63, NumHeads = 255 */
        movs  r0, #63
        strh  r0, [r9, #24]
        movs  r0, #255
        strh  r0, [r9, #26]
        /* HiddSec = 2048 */
        str   r5, [r9, #28]
        /* TotSec32 = part_sec */
        str   r6, [r9, #32]
        /* FATSz32 = fat_size */
        str   r8, [r9, #36]
        /* RootClus = 2 */
        movs  r0, #2
        str   r0, [r9, #44]
        /* FSInfo = 1, BkBootSec = 6 */
        movs  r0, #1
        strh  r0, [r9, #48]
        movs  r0, #6
        strh  r0, [r9, #50]
        /* DrvNum = 0x80, BootSig = 0x29 */
        movs  r0, #0x80
        strb  r0, [r9, #64]
        movs  r0, #0x29
        strb  r0, [r9, #66]
        /* VolID */
        mov32 r0, 0x46343037
        str   r0, [r9, #67]
        /* FilSysType = "FAT32   " at +82 */
        mov32 r0, 0x33544146            /* "FAT3" */
        str   r0, [r9, #82]
        mov32 r0, 0x20202032            /* "2   " */
        str   r0, [r9, #86]
        movs  r0, #0x55
        strb  r0, [r9, #510]
        movs  r0, #0xAA
        strb  r0, [r9, #511]

        mov   r0, r5                    /* LBA 2048 */
        mov   r1, r9
        bl    sd_write_sector
        cmp   r0, #0
        bne   .Lff_err
        adds  r0, r5, #6                /* Backup BPB at LBA 2054 */
        mov   r1, r9
        bl    sd_write_sector

        /* 3. Write FSInfo at LBA 2049 */
        mov   r0, r9
        bl    fat_zero_sec
        mov32 r0, 0x41615252
        str   r0, [r9, #0]
        mov32 r0, 0x61417272
        str   r0, [r9, #484]
        mvn   r0, #0
        str   r0, [r9, #488]            /* Free_Count = unknown */
        movs  r0, #3
        str   r0, [r9, #492]            /* Nxt_Free = 3 */
        mov32 r0, 0xAA550000
        str   r0, [r9, #508]
        adds  r0, r5, #1
        mov   r1, r9
        bl    sd_write_sector

        /* 4. Zero first 16 sectors of FAT1 & FAT2, then initialize FAT sector 0 */
        mov   r0, r9
        bl    fat_zero_sec
        adds  r10, r5, #32              /* r10 = fat1_lba = 2080 */
        movs  r4, #1
1:      adds  r0, r10, r4
        mov   r1, r9
        bl    sd_write_sector
        adds  r0, r10, r8
        adds  r0, r0, r4
        mov   r1, r9
        bl    sd_write_sector
        adds  r4, r4, #1
        cmp   r4, #16
        blo   1b

        /* FAT sector 0: [0]=0x0FFFFFF8, [1]=0x0FFFFFFF, [2]=0x0FFFFFFF (root dir) */
        mov32 r0, 0x0FFFFFF8
        str   r0, [r9, #0]
        mov32 r0, 0x0FFFFFFF
        str   r0, [r9, #4]
        str   r0, [r9, #8]
        mov   r0, r10
        mov   r1, r9
        bl    sd_write_sector
        cmp   r0, #0
        bne   .Lff_err
        adds  r0, r10, r8               /* FAT2 sector 0 */
        mov   r1, r9
        bl    sd_write_sector

        /* 5. Zero entire root directory cluster 2 (data_lba .. data_lba + spc - 1) */
        mov   r0, r9
        bl    fat_zero_sec
        adds  r10, r10, r8, lsl #1      /* data_lba = fat1_lba + 2 * fat_size */
        movs  r4, #0
2:      adds  r0, r10, r4
        mov   r1, r9
        bl    sd_write_sector
        cmp   r0, #0
        bne   .Lff_err
        adds  r4, r4, #1
        cmp   r4, r7
        blo   2b

        /* 6. Mount the newly formatted FAT32 volume */
        bl    fat_mount
        pop   {r4-r10, pc}

.Lff_err:
        mov   r0, #-39
        pop   {r4-r10, pc}

    .ltorg

/* ===================================================================
 * FAT32 Cluster & Table Primitives
 * =================================================================== */

/* fat_clus_to_lba ( r0 = clus ) -> r0 = lba */
fat_clus_to_lba:
        mov32 r1, FAT_VOL
        ldr   r2, [r1, #FV_SPC]
        ldr   r3, [r1, #FV_DATA_LBA]
        subs  r0, r0, #2
        mla   r0, r0, r2, r3
        bx    lr

/* fat_load_tbl_sec ( r0 = fat_sec_idx ) -> r0 (0 = OK, neg = err) */
fat_load_tbl_sec:
        push  {r4, lr}
        mov32 r4, FAT_VOL
        ldr   r1, [r4, #FV_FAT_LBA]
        adds  r1, r1, r0                /* target FAT1 LBA */
        ldr   r2, [r4, #FV_CACHE_LBA]
        cmp   r1, r2
        beq   1f
        mov   r0, r1
        mov   r4, r1
        mov32 r1, FAT_TBL_BUF
        bl    sd_read_sector
        cmp   r0, #0
        bne   2f
        mov32 r1, FAT_VOL
        str   r4, [r1, #FV_CACHE_LBA]
1:      movs  r0, #0
2:      pop   {r4, pc}

/* fat_get_entry ( r0 = clus ) -> r0 = next_clus (masked 28-bit) */
fat_get_entry:
        push  {r4, lr}
        mov   r4, r0
        lsrs  r0, r4, #7                /* fat_sec_idx = clus / 128 */
        bl    fat_load_tbl_sec
        cmp   r0, #0
        bne   9f
        and   r1, r4, #127
        mov32 r2, FAT_TBL_BUF
        ldr   r0, [r2, r1, lsl #2]
        bic   r0, r0, #0xF0000000
        pop   {r4, pc}
9:      mov32 r0, 0x0FFFFFFF
        pop   {r4, pc}

/* fat_set_entry ( r0 = clus, r1 = val ) -> r0 (0 = OK, neg = err) */
fat_set_entry:
        push  {r4-r6, lr}
        mov   r4, r0                    /* clus */
        mov   r5, r1                    /* val */
        lsrs  r6, r4, #7                /* fat_sec_idx */
        mov   r0, r6
        bl    fat_load_tbl_sec
        cmp   r0, #0
        bne   9f
        and   r1, r4, #127
        mov32 r2, FAT_TBL_BUF
        ldr   r3, [r2, r1, lsl #2]
        and   r3, r3, #0xF0000000       /* preserve top 4 bits */
        bic   r5, r5, #0xF0000000
        orr   r3, r3, r5
        str   r3, [r2, r1, lsl #2]
        /* Write back to FAT1 and FAT2 */
        mov32 r4, FAT_VOL
        ldr   r0, [r4, #FV_FAT_LBA]
        adds  r0, r0, r6
        mov32 r1, FAT_TBL_BUF
        bl    sd_write_sector
        cmp   r0, #0
        bne   9f
        ldr   r0, [r4, #FV_NUM_FATS]
        cmp   r0, #2
        blo   1f
        ldr   r0, [r4, #FV_FAT_LBA]
        ldr   r3, [r4, #FV_FAT_SIZE]
        adds  r0, r0, r3
        adds  r0, r0, r6
        mov32 r1, FAT_TBL_BUF
        bl    sd_write_sector
        cmp   r0, #0
        bne   9f
1:      movs  r0, #0
9:      pop   {r4-r6, pc}

/* fat_alloc_clus ( r0 = prev_clus ) -> r0 = new_clus (0 if disk full) */
fat_alloc_clus:
        push  {r4-r7, lr}
        mov   r4, r0                    /* prev_clus */
        movs  r5, #2                    /* start scanning at cluster 2 */
        mov32 r6, FAT_VOL
        ldr   r6, [r6, #FV_TOTAL_CLUS]
        adds  r6, r6, #2
        mov32 r7, 2048                  /* scan up to 2048 clusters */
        cmp   r6, r7
        it    hi
        movhi r6, r7
1:      cmp   r5, r6
        bhs   9f                        /* full */
        mov   r0, r5
        bl    fat_get_entry
        cmp   r0, #0
        beq   2f
        adds  r5, r5, #1
        b     1b
2:      /* Mark r5 as EOC */
        mov   r0, r5
        mov32 r1, 0x0FFFFFFF
        bl    fat_set_entry
        cmp   r0, #0
        bne   9f
        /* Link prev_clus -> r5 if prev_clus >= 2 */
        cmp   r4, #2
        blo   3f
        mov   r0, r4
        mov   r1, r5
        bl    fat_set_entry
        cmp   r0, #0
        bne   9f
3:      mov   r0, r5
        pop   {r4-r7, pc}
9:      movs  r0, #0
        pop   {r4-r7, pc}

/* fat_free_chain ( r0 = start_clus ) */
fat_free_chain:
        push  {r4, r5, lr}
        mov   r4, r0
1:      cmp   r4, #2
        blo   9f
        mov32 r1, 0x0FFFFFF8
        cmp   r4, r1
        bhs   9f
        mov   r0, r4
        bl    fat_get_entry
        mov   r5, r0                    /* next_clus */
        mov   r0, r4
        movs  r1, #0
        bl    fat_set_entry
        mov   r4, r5
        b     1b
9:      pop   {r4, r5, pc}

/* ===================================================================
 * 8.3 Filename & Root Directory Operations
 * =================================================================== */

/* fat_name_to_83 ( r0 = src, r1 = len, r2 = dst11 ) -> r0 (0 = OK, -1 = bad) */
fat_name_to_83:
        push  {r4-r6, lr}
        /* Strip leading '/' if present */
        cmp   r1, #0
        beq   9f
        ldrb  r3, [r0]
        cmp   r3, #'/'
        bne   1f
        adds  r0, r0, #1
        subs  r1, r1, #1
        cmp   r1, #0
        beq   9f
1:      /* Fill dst11 with 11 spaces */
        movs  r3, #' '
        movs  r4, #0
2:      strb  r3, [r2, r4]
        adds  r4, r4, #1
        cmp   r4, #11
        blo   2b

        /* Copy base name (up to 8 chars, stop at '.') */
        movs  r4, #0                    /* dst idx */
        movs  r5, #0                    /* src idx */
3:      cmp   r5, r1
        bhs   8f
        ldrb  r6, [r0, r5]
        adds  r5, r5, #1
        cmp   r6, #'.'
        beq   4f
        /* Uppercase a..z */
        cmp   r6, #'a'
        blo   31f
        cmp   r6, #'z'
        bhi   31f
        subs  r6, r6, #32
31:     cmp   r4, #8
        bhs   3b
        strb  r6, [r2, r4]
        adds  r4, r4, #1
        b     3b
4:      /* Copy extension (up to 3 chars) */
        movs  r4, #8
5:      cmp   r5, r1
        bhs   8f
        ldrb  r6, [r0, r5]
        adds  r5, r5, #1
        cmp   r6, #'a'
        blo   51f
        cmp   r6, #'z'
        bhi   51f
        subs  r6, r6, #32
51:     cmp   r4, #11
        bhs   5b
        strb  r6, [r2, r4]
        adds  r4, r4, #1
        b     5b
8:      ldrb  r3, [r2, #0]
        cmp   r3, #' '
        beq   9f                        /* empty base name */
        movs  r0, #0
        pop   {r4-r6, pc}
9:      mvn   r0, #0
        pop   {r4-r6, pc}

/* fat_find_entry ( r0 = name11, r1 = out_info[5] ) -> r0 (0 = found, -1 = not found)
 * out_info: +0=dir_lba, +4=dir_off, +8=first_clus, +12=size, +16=attr
 */
fat_find_entry:
        push  {r4-r10, lr}
        mov   r4, r0                    /* name11 */
        mov   r5, r1                    /* out_info */
        mov32 r0, FAT_VOL
        ldr   r6, [r0, #FV_ROOT_CLUS]   /* cur_clus */
        ldr   r7, [r0, #FV_SPC]         /* spc */
1:      mov   r0, r6
        bl    fat_clus_to_lba
        mov   r8, r0                    /* base lba */
        movs  r9, #0                    /* sec idx in cluster */
2:      adds  r0, r8, r9
        mov32 r1, FAT_SEC_BUF
        bl    sd_read_sector
        cmp   r0, #0
        bne   9f
        movs  r10, #0                   /* byte offset 0..480 */
3:      mov32 r1, FAT_SEC_BUF
        adds  r1, r1, r10
        ldrb  r2, [r1, #0]
        cmp   r2, #0x00
        beq   9f                        /* end of directory */
        cmp   r2, #0xE5
        beq   4f                        /* deleted */
        ldrb  r2, [r1, #11]             /* attr */
        tst   r2, #0x08                 /* volume label / LFN */
        bne   4f
        /* Compare 11-byte name */
        movs  r3, #0
31:     ldrb  r0, [r1, r3]
        ldrb  r2, [r4, r3]
        cmp   r0, r2
        bne   4f
        adds  r3, r3, #1
        cmp   r3, #11
        blo   31b
        /* Match! Fill out_info */
        adds  r0, r8, r9
        str   r0, [r5, #0]              /* dir_lba */
        str   r10, [r5, #4]             /* dir_off */
        ldrh  r2, [r1, #20]             /* first_clus_hi */
        ldrh  r3, [r1, #26]             /* first_clus_lo */
        orr   r2, r3, r2, lsl #16
        str   r2, [r5, #8]              /* first_clus */
        ldr   r2, [r1, #28]
        str   r2, [r5, #12]             /* size */
        ldrb  r2, [r1, #11]
        str   r2, [r5, #16]             /* attr */
        movs  r0, #0
        pop   {r4-r10, pc}
4:      adds  r10, r10, #32
        cmp   r10, #512
        blo   3b
        adds  r9, r9, #1
        cmp   r9, r7
        blo   2b
        /* Follow root directory cluster chain */
        mov   r0, r6
        bl    fat_get_entry
        mov   r6, r0
        mov32 r1, 0x0FFFFFF8
        cmp   r6, r1
        blo   1b
9:      mvn   r0, #0
        pop   {r4-r10, pc}

/* fat_create_entry ( r0 = name11, r1 = out_info[5] ) -> r0 (0 = OK, neg = err) */
fat_create_entry:
        push  {r4-r10, lr}
        mov   r4, r0                    /* name11 */
        mov   r5, r1                    /* out_info */
        mov32 r0, FAT_VOL
        ldr   r6, [r0, #FV_ROOT_CLUS]
        ldr   r7, [r0, #FV_SPC]
1:      mov   r0, r6
        bl    fat_clus_to_lba
        mov   r8, r0
        movs  r9, #0
2:      adds  r0, r8, r9
        mov32 r1, FAT_SEC_BUF
        bl    sd_read_sector
        cmp   r0, #0
        bne   9f
        movs  r10, #0
3:      mov32 r1, FAT_SEC_BUF
        adds  r1, r1, r10
        ldrb  r2, [r1, #0]
        cmp   r2, #0x00
        beq   4f
        cmp   r2, #0xE5
        beq   4f
        adds  r10, r10, #32
        cmp   r10, #512
        blo   3b
        adds  r9, r9, #1
        cmp   r9, r7
        blo   2b
        /* Extend root directory cluster chain if full */
        mov   r0, r6
        bl    fat_get_entry
        mov32 r2, 0x0FFFFFF8
        cmp   r0, r2
        blo   31f
        mov   r0, r6
        bl    fat_alloc_clus
        cmp   r0, #0
        beq   9f
        /* Zero newly allocated directory cluster */
        mov   r6, r0
        bl    fat_clus_to_lba
        mov   r8, r0
        mov32 r0, FAT_SEC_BUF
        bl    fat_zero_sec
        movs  r9, #0
30:     adds  r0, r8, r9
        mov32 r1, FAT_SEC_BUF
        bl    sd_write_sector
        adds  r9, r9, #1
        cmp   r9, r7
        blo   30b
        b     1b
31:     mov   r6, r0
        b     1b
4:      /* Free slot found at r1 = FAT_SEC_BUF + r10! Zero 32 bytes & write 8.3 entry */
        movs  r2, #0
        movs  r3, #0
41:     str   r2, [r1, r3]
        adds  r3, r3, #4
        cmp   r3, #32
        blo   41b
        movs  r3, #0
42:     ldrb  r2, [r4, r3]
        strb  r2, [r1, r3]
        adds  r3, r3, #1
        cmp   r3, #11
        blo   42b
        movs  r2, #0x20                 /* ATTR_ARCHIVE */
        strb  r2, [r1, #11]
        adds  r0, r8, r9
        mov32 r1, FAT_SEC_BUF
        bl    sd_write_sector
        cmp   r0, #0
        bne   9f
        /* Populate out_info */
        adds  r0, r8, r9
        str   r0, [r5, #0]
        str   r10, [r5, #4]
        movs  r0, #0
        str   r0, [r5, #8]              /* first_clus = 0 */
        str   r0, [r5, #12]             /* size = 0 */
        movs  r0, #0x20
        str   r0, [r5, #16]
        movs  r0, #0
        pop   {r4-r10, pc}
9:      mov   r0, #-38
        pop   {r4-r10, pc}

/* fat_update_entry ( r0 = fd_ptr ) -> r0 (0 = OK, neg = err) */
fat_update_entry:
        push  {r4, r5, lr}
        mov   r4, r0
        ldr   r0, [r4, #FD_DIR_LBA]
        mov32 r1, FAT_SEC_BUF
        bl    sd_read_sector
        cmp   r0, #0
        bne   9f
        ldr   r1, [r4, #FD_DIR_OFF]
        mov32 r2, FAT_SEC_BUF
        adds  r2, r2, r1
        ldr   r3, [r4, #FD_FIRST_CLUS]
        strh  r3, [r2, #26]             /* first_clus_lo */
        lsrs  r3, r3, #16
        strh  r3, [r2, #20]             /* first_clus_hi */
        ldr   r3, [r4, #FD_SIZE]
        str   r3, [r2, #28]             /* size */
        ldr   r0, [r4, #FD_DIR_LBA]
        mov32 r1, FAT_SEC_BUF
        bl    sd_write_sector
        cmp   r0, #0
        bne   9f
        ldr   r1, [r4, #FD_FLAGS]
        bic   r1, r1, #16               /* clear dirty bit */
        str   r1, [r4, #FD_FLAGS]
        movs  r0, #0
9:      pop   {r4, r5, pc}

    .ltorg

/* ===================================================================
 * File Descriptor & Stream Operations (backing Forth FILE / FILE-EXT)
 * =================================================================== */

/* fat_fd_ptr ( r0 = fid ) -> r0 = fd_ptr (or 0 if invalid/closed) */
fat_fd_ptr:
        cmp   r0, #1
        blo   9f
        cmp   r0, #4
        bhi   9f
        subs  r0, r0, #1
        movs  r1, #FD_SIZE_BYTES
        mul   r0, r0, r1
        mov32 r1, FAT_FDS
        adds  r0, r0, r1
        ldr   r1, [r0, #FD_FLAGS]
        tst   r1, #1                    /* open bit */
        beq   9f
        bx    lr
9:      movs  r0, #0
        bx    lr

/* fat_alloc_fd () -> r0 = fid (1..4) or 0, r1 = fd_ptr */
fat_alloc_fd:
        mov32 r1, FAT_FDS
        movs  r0, #1
1:      ldr   r2, [r1, #FD_FLAGS]
        tst   r2, #1
        beq   2f
        adds  r1, r1, #FD_SIZE_BYTES
        adds  r0, r0, #1
        cmp   r0, #4
        bls   1b
        movs  r0, #0
        movs  r1, #0
2:      bx    lr

/* fat_open ( r0 = name, r1 = len, r2 = fam ) -> r0 = fid, r1 = ior */
fat_open:
        push  {r4-r7, lr}
        sub   sp, sp, #36               /* sp+0: name11(12B), sp+12: info(20B) */
        mov   r4, r0
        mov   r5, r1
        mov   r6, r2                    /* fam */
        bl    fat_ensure_mounted
        cmp   r0, #0
        bne   .Lfo_fail
        mov   r0, r4
        mov   r1, r5
        mov   r2, sp
        bl    fat_name_to_83
        cmp   r0, #0
        bne   .Lfo_fail
        mov   r0, sp
        adds  r1, sp, #12
        bl    fat_find_entry
        cmp   r0, #0
        bne   .Lfo_nofile
        bl    fat_alloc_fd
        cmp   r0, #0
        beq   .Lfo_fail
        mov   r7, r0                    /* fid */
        /* Populate FD at r1 */
        orr   r2, r6, #1                /* open | fam */
        str   r2, [r1, #FD_FLAGS]
        ldr   r2, [sp, #12 + 8]         /* first_clus */
        str   r2, [r1, #FD_FIRST_CLUS]
        str   r2, [r1, #FD_CUR_CLUS]
        movs  r2, #0
        str   r2, [r1, #FD_CUR_CIDX]
        str   r2, [r1, #FD_POS]
        ldr   r2, [sp, #12 + 12]        /* size */
        str   r2, [r1, #FD_SIZE]
        ldr   r2, [sp, #12 + 0]         /* dir_lba */
        str   r2, [r1, #FD_DIR_LBA]
        ldr   r2, [sp, #12 + 4]         /* dir_off */
        str   r2, [r1, #FD_DIR_OFF]
        mov   r0, r7                    /* fid */
        movs  r1, #0                    /* ior = 0 */
        add   sp, sp, #36
        pop   {r4-r7, pc}
.Lfo_nofile:
        movs  r0, #0
        mov   r1, #-38                  /* non-existent file */
        add   sp, sp, #36
        pop   {r4-r7, pc}
.Lfo_fail:
        movs  r0, #0
        mov   r1, #-37                  /* I/O exception */
        add   sp, sp, #36
        pop   {r4-r7, pc}

/* fat_create ( r0 = name, r1 = len, r2 = fam ) -> r0 = fid, r1 = ior */
fat_create:
        push  {r4-r7, lr}
        sub   sp, sp, #36
        mov   r4, r0
        mov   r5, r1
        mov   r6, r2                    /* fam */
        bl    fat_ensure_mounted
        cmp   r0, #0
        bne   .Lfc_fail
        mov   r0, r4
        mov   r1, r5
        mov   r2, sp
        bl    fat_name_to_83
        cmp   r0, #0
        bne   .Lfc_fail
        mov   r0, sp
        adds  r1, sp, #12
        bl    fat_find_entry
        cmp   r0, #0
        bne   1f
        /* Existing file -> free cluster chain and truncate to 0 */
        ldr   r0, [sp, #12 + 8]
        bl    fat_free_chain
        movs  r0, #0
        str   r0, [sp, #12 + 8]
        str   r0, [sp, #12 + 12]
        b     2f
1:      /* Create new directory entry */
        mov   r0, sp
        adds  r1, sp, #12
        bl    fat_create_entry
        cmp   r0, #0
        bne   .Lfc_fail
2:      bl    fat_alloc_fd
        cmp   r0, #0
        beq   .Lfc_fail
        mov   r7, r0                    /* fid */
        orr   r2, r6, #17               /* open(1) | dirty(16) | fam */
        str   r2, [r1, #FD_FLAGS]
        movs  r2, #0
        str   r2, [r1, #FD_FIRST_CLUS]
        str   r2, [r1, #FD_CUR_CLUS]
        str   r2, [r1, #FD_CUR_CIDX]
        str   r2, [r1, #FD_POS]
        str   r2, [r1, #FD_SIZE]
        ldr   r2, [sp, #12 + 0]
        str   r2, [r1, #FD_DIR_LBA]
        ldr   r2, [sp, #12 + 4]
        str   r2, [r1, #FD_DIR_OFF]
        mov   r0, r1
        bl    fat_update_entry
        mov   r0, r7
        movs  r1, #0
        add   sp, sp, #36
        pop   {r4-r7, pc}
.Lfc_fail:
        movs  r0, #0
        mov   r1, #-37
        add   sp, sp, #36
        pop   {r4-r7, pc}

/* fat_close ( r0 = fid ) -> r0 = ior */
fat_close:
        push  {r4, lr}
        bl    fat_fd_ptr
        cmp   r0, #0
        beq   9f
        mov   r4, r0
        ldr   r1, [r4, #FD_FLAGS]
        tst   r1, #16                   /* dirty? */
        beq   1f
        mov   r0, r4
        bl    fat_update_entry
1:      movs  r1, #0
        str   r1, [r4, #FD_FLAGS]
        movs  r0, #0
        pop   {r4, pc}
9:      mov   r0, #-37
        pop   {r4, pc}

/* fat_seek_clus ( r0 = fd_ptr, r1 = target_cidx, r2 = alloc_flag ) -> r0 = clus (0 on err/EOF) */
fat_seek_clus:
        push  {r4-r7, lr}
        mov   r4, r0                    /* fd */
        mov   r5, r1                    /* target_cidx */
        mov   r6, r2                    /* alloc_flag */
        ldr   r7, [r4, #FD_FIRST_CLUS]
        cmp   r7, #2
        bhs   1f
        /* Empty file */
        cmp   r6, #0
        beq   9f
        movs  r0, #0
        bl    fat_alloc_clus
        cmp   r0, #0
        beq   9f
        mov   r7, r0
        str   r7, [r4, #FD_FIRST_CLUS]
        str   r7, [r4, #FD_CUR_CLUS]
        movs  r0, #0
        str   r0, [r4, #FD_CUR_CIDX]
        ldr   r1, [r4, #FD_FLAGS]
        orr   r1, r1, #16               /* dirty */
        str   r1, [r4, #FD_FLAGS]
1:      /* Start from cur_clus if cur_cidx <= target_cidx, else from first_clus */
        ldr   r0, [r4, #FD_CUR_CIDX]
        ldr   r1, [r4, #FD_CUR_CLUS]
        cmp   r1, #2
        blo   2f
        cmp   r0, r5
        bls   3f
2:      movs  r0, #0
        mov   r1, r7
3:      /* Walk from (r0 = idx, r1 = clus) to target r5 */
        cmp   r0, r5
        bhs   4f
        push  {r0, r1}
        mov   r0, r1
        bl    fat_get_entry
        mov   r2, r0                    /* next_clus */
        pop   {r0, r1}
        mov32 r3, 0x0FFFFFF8
        cmp   r2, r3
        blo   31f
        /* End of chain -> allocate if alloc_flag != 0 */
        cmp   r6, #0
        beq   9f
        push  {r0}
        mov   r0, r1
        bl    fat_alloc_clus
        mov   r2, r0
        pop   {r0}
        cmp   r2, #0
        beq   9f
31:     mov   r1, r2
        adds  r0, r0, #1
        b     3b
4:      str   r1, [r4, #FD_CUR_CLUS]
        str   r5, [r4, #FD_CUR_CIDX]
        mov   r0, r1
        pop   {r4-r7, pc}
9:      movs  r0, #0
        pop   {r4-r7, pc}

/* fat_read ( r0 = dst, r1 = count, r2 = fid ) -> r0 = actual, r1 = ior */
fat_read:
        push  {r4-r11, lr}
        mov   r4, r0                    /* dst */
        mov   r5, r1                    /* req */
        mov   r0, r2
        bl    fat_fd_ptr
        cmp   r0, #0
        beq   .Lfr_err
        mov   r6, r0                    /* fd */
        /* Clamp req to (size - pos) */
        ldr   r0, [r6, #FD_SIZE]
        ldr   r1, [r6, #FD_POS]
        cmp   r1, r0
        bhs   .Lfr_eof
        subs  r0, r0, r1
        cmp   r5, r0
        it    hi
        movhi r5, r0                    /* r5 = bytes remaining to read */
        movs  r7, #0                    /* r7 = total read */
        mov32 r8, FAT_VOL
        ldr   r8, [r8, #FV_SPC]
        lsls  r8, r8, #9                /* r8 = bytes_per_clus */
1:      cmp   r5, #0
        beq   .Lfr_ok
        ldr   r9, [r6, #FD_POS]
        udiv  r10, r9, r8               /* cidx = pos / bpc */
        mls   r11, r10, r8, r9          /* off_in_clus = pos % bpc */
        mov   r0, r6
        mov   r1, r10
        movs  r2, #0
        bl    fat_seek_clus
        cmp   r0, #0
        beq   .Lfr_ok
        bl    fat_clus_to_lba
        lsrs  r1, r11, #9               /* sec_in_clus */
        adds  r0, r0, r1
        mov32 r1, FAT_SEC_BUF
        bl    sd_read_sector
        cmp   r0, #0
        bne   .Lfr_err
        /* Copy min(r5, 512 - sec_off) bytes */
        ubfx  r1, r11, #0, #9           /* sec_off (r11 & 511) */
        rsb   r2, r1, #512              /* avail in sector */
        cmp   r5, r2
        it    lo
        movlo r2, r5                    /* chunk */
        mov32 r3, FAT_SEC_BUF
        adds  r3, r3, r1
        movs  r0, #0
2:      ldrb  r10, [r3, r0]
        strb  r10, [r4, r0]
        adds  r0, r0, #1
        cmp   r0, r2
        blo   2b
        adds  r4, r4, r2
        adds  r7, r7, r2
        subs  r5, r5, r2
        adds  r9, r9, r2
        str   r9, [r6, #FD_POS]
        b     1b
.Lfr_eof:
        movs  r7, #0
.Lfr_ok:
        mov   r0, r7
        movs  r1, #0
        pop   {r4-r11, pc}
.Lfr_err:
        movs  r0, #0
        mov   r1, #-37
        pop   {r4-r11, pc}

/* fat_write ( r0 = src, r1 = count, r2 = fid ) -> r0 = ior */
fat_write:
        push  {r4-r11, lr}
        mov   r4, r0                    /* src */
        mov   r5, r1                    /* rem */
        mov   r0, r2
        bl    fat_fd_ptr
        cmp   r0, #0
        beq   .Lfw_err
        mov   r6, r0                    /* fd */
        mov32 r8, FAT_VOL
        ldr   r8, [r8, #FV_SPC]
        lsls  r8, r8, #9                /* bpc */
1:      cmp   r5, #0
        beq   .Lfw_ok
        ldr   r9, [r6, #FD_POS]
        udiv  r10, r9, r8               /* cidx */
        mls   r11, r10, r8, r9          /* off_in_clus */
        mov   r0, r6
        mov   r1, r10
        movs  r2, #1                    /* allocate if needed */
        bl    fat_seek_clus
        cmp   r0, #0
        beq   .Lfw_err
        bl    fat_clus_to_lba
        lsrs  r1, r11, #9
        adds  r7, r0, r1                /* r7 = target sector LBA */
        ubfx  r1, r11, #0, #9           /* sec_off (r11 & 511) */
        rsb   r2, r1, #512
        cmp   r5, r2
        it    lo
        movlo r2, r5                    /* chunk */
        /* Read-modify-write if partial sector */
        cmp   r2, #512
        beq   2f
        push  {r1, r2}
        mov   r0, r7
        mov32 r1, FAT_SEC_BUF
        bl    sd_read_sector
        pop   {r1, r2}
2:      mov32 r3, FAT_SEC_BUF
        adds  r3, r3, r1
        movs  r0, #0
3:      ldrb  r10, [r4, r0]
        strb  r10, [r3, r0]
        adds  r0, r0, #1
        cmp   r0, r2
        blo   3b
        push  {r2}
        mov   r0, r7
        mov32 r1, FAT_SEC_BUF
        bl    sd_write_sector
        pop   {r2}
        cmp   r0, #0
        bne   .Lfw_err
        adds  r4, r4, r2
        subs  r5, r5, r2
        adds  r9, r9, r2
        str   r9, [r6, #FD_POS]
        ldr   r0, [r6, #FD_SIZE]
        cmp   r9, r0
        it    hi
        strhi r9, [r6, #FD_SIZE]
        ldr   r0, [r6, #FD_FLAGS]
        orr   r0, r0, #16               /* dirty */
        str   r0, [r6, #FD_FLAGS]
        b     1b
.Lfw_ok:
        movs  r0, #0
        pop   {r4-r11, pc}
.Lfw_err:
        mov   r0, #-37
        pop   {r4-r11, pc}

/* fat_read_line ( r0 = buf, r1 = max_len, r2 = fid ) -> r0 = len, r1 = flag, r2 = ior */
fat_read_line:
        push  {r4-r7, lr}
        sub   sp, sp, #4                /* 1-byte temp */
        mov   r4, r0                    /* buf */
        mov   r5, r1                    /* max_len */
        mov   r6, r2                    /* fid */
        movs  r7, #0                    /* count */
        /* Check if already at EOF */
        mov   r0, r6
        bl    fat_fd_ptr
        cmp   r0, #0
        beq   .Lfrl_err
        ldr   r1, [r0, #FD_POS]
        ldr   r2, [r0, #FD_SIZE]
        cmp   r1, r2
        bhs   .Lfrl_eof
1:      cmp   r7, r5
        bhs   .Lfrl_done
        mov   r0, sp
        movs  r1, #1
        mov   r2, r6
        bl    fat_read
        cmp   r1, #0
        bne   .Lfrl_err
        cmp   r0, #0
        beq   .Lfrl_done                /* hit EOF after reading >0 chars */
        ldrb  r0, [sp]
        cmp   r0, #10                   /* '\n' */
        beq   .Lfrl_done
        cmp   r0, #13                   /* '\r' -> skip */
        beq   1b
        strb  r0, [r4, r7]
        adds  r7, r7, #1
        b     1b
.Lfrl_done:
        mov   r0, r7                    /* u2 */
        mvn   r1, #0                    /* flag = TRUE */
        movs  r2, #0                    /* ior = 0 */
        add   sp, sp, #4
        pop   {r4-r7, pc}
.Lfrl_eof:
        movs  r0, #0
        movs  r1, #0                    /* flag = FALSE */
        movs  r2, #0                    /* ior = 0 */
        add   sp, sp, #4
        pop   {r4-r7, pc}
.Lfrl_err:
        movs  r0, #0
        movs  r1, #0
        mov   r2, #-37
        add   sp, sp, #4
        pop   {r4-r7, pc}

/* fat_resize ( r0 = new_size, r1 = fid ) -> r0 = ior */
fat_resize:
        push  {r4-r6, lr}
        mov   r4, r0                    /* new_size */
        mov   r0, r1
        bl    fat_fd_ptr
        cmp   r0, #0
        beq   9f
        mov   r5, r0                    /* fd */
        ldr   r6, [r5, #FD_SIZE]
        cmp   r4, r6
        beq   8f
        cmp   r4, #0
        bne   1f
        /* Truncate to 0: free entire chain */
        ldr   r0, [r5, #FD_FIRST_CLUS]
        bl    fat_free_chain
        movs  r0, #0
        str   r0, [r5, #FD_FIRST_CLUS]
        str   r0, [r5, #FD_CUR_CLUS]
        str   r0, [r5, #FD_CUR_CIDX]
        str   r0, [r5, #FD_SIZE]
        str   r0, [r5, #FD_POS]
        b     7f
1:      /* Ensure clusters up to (new_size - 1) exist; free trailing if shrinking */
        mov32 r1, FAT_VOL
        ldr   r1, [r1, #FV_SPC]
        lsls  r1, r1, #9                /* bpc */
        subs  r2, r4, #1
        udiv  r2, r2, r1                /* last_cidx */
        mov   r0, r5
        mov   r1, r2
        movs  r2, #1                    /* allocate if growing */
        bl    fat_seek_clus
        cmp   r0, #0
        beq   9f
        /* If shrinking, free clusters after r0 */
        cmp   r4, r6
        bhs   2f
        push  {r0}
        bl    fat_get_entry
        bl    fat_free_chain
        pop   {r0}
        mov32 r1, 0x0FFFFFFF
        bl    fat_set_entry
2:      str   r4, [r5, #FD_SIZE]
        ldr   r0, [r5, #FD_POS]
        cmp   r0, r4
        it    hi
        strhi r4, [r5, #FD_POS]
7:      mov   r0, r5
        bl    fat_update_entry
8:      movs  r0, #0
        pop   {r4-r6, pc}
9:      mov   r0, #-37
        pop   {r4-r6, pc}

/* fat_delete ( r0 = name, r1 = len ) -> r0 = ior */
fat_delete:
        push  {r4, r5, lr}
        sub   sp, sp, #36
        mov   r4, r0
        mov   r5, r1
        bl    fat_ensure_mounted
        cmp   r0, #0
        bne   9f
        mov   r0, r4
        mov   r1, r5
        mov   r2, sp
        bl    fat_name_to_83
        cmp   r0, #0
        bne   9f
        mov   r0, sp
        adds  r1, sp, #12
        bl    fat_find_entry
        cmp   r0, #0
        bne   8f
        /* Free cluster chain */
        ldr   r0, [sp, #12 + 8]
        bl    fat_free_chain
        /* Mark directory entry deleted (0xE5) */
        ldr   r0, [sp, #12 + 0]
        mov32 r1, FAT_SEC_BUF
        bl    sd_read_sector
        cmp   r0, #0
        bne   9f
        ldr   r1, [sp, #12 + 4]
        mov32 r2, FAT_SEC_BUF
        movs  r3, #0xE5
        strb  r3, [r2, r1]
        ldr   r0, [sp, #12 + 0]
        mov32 r1, FAT_SEC_BUF
        bl    sd_write_sector
        add   sp, sp, #36
        pop   {r4, r5, pc}
8:      mov   r0, #-38
        add   sp, sp, #36
        pop   {r4, r5, pc}
9:      mov   r0, #-37
        add   sp, sp, #36
        pop   {r4, r5, pc}

/* fat_rename ( r0 = old, r1 = old_len, r2 = new, r3 = new_len ) -> r0 = ior */
fat_rename:
        push  {r4-r7, lr}
        sub   sp, sp, #48               /* sp+0: old11(12), sp+12: new11(12), sp+24: info(20) */
        mov   r4, r0
        mov   r5, r1
        mov   r6, r2
        mov   r7, r3
        bl    fat_ensure_mounted
        cmp   r0, #0
        bne   9f
        mov   r0, r4
        mov   r1, r5
        mov   r2, sp
        bl    fat_name_to_83
        cmp   r0, #0
        bne   9f
        mov   r0, r6
        mov   r1, r7
        adds  r2, sp, #12
        bl    fat_name_to_83
        cmp   r0, #0
        bne   9f
        /* Ensure new name does not already exist */
        adds  r0, sp, #12
        adds  r1, sp, #24
        bl    fat_find_entry
        cmp   r0, #0
        beq   9f
        /* Find old entry */
        mov   r0, sp
        adds  r1, sp, #24
        bl    fat_find_entry
        cmp   r0, #0
        bne   8f
        /* Read dir sector, overwrite 11-byte name, write back */
        ldr   r0, [sp, #24 + 0]
        mov32 r1, FAT_SEC_BUF
        bl    sd_read_sector
        cmp   r0, #0
        bne   9f
        ldr   r1, [sp, #24 + 4]
        mov32 r2, FAT_SEC_BUF
        adds  r2, r2, r1
        adds  r3, sp, #12
        movs  r0, #0
1:      ldrb  r4, [r3, r0]
        strb  r4, [r2, r0]
        adds  r0, r0, #1
        cmp   r0, #11
        blo   1b
        ldr   r0, [sp, #24 + 0]
        mov32 r1, FAT_SEC_BUF
        bl    sd_write_sector
        add   sp, sp, #48
        pop   {r4-r7, pc}
8:      mov   r0, #-38
        add   sp, sp, #48
        pop   {r4-r7, pc}
9:      mov   r0, #-37
        add   sp, sp, #48
        pop   {r4-r7, pc}

/* fat_status ( r0 = name, r1 = len ) -> r0 = attr, r1 = ior */
fat_status:
        push  {r4, r5, lr}
        sub   sp, sp, #36
        mov   r4, r0
        mov   r5, r1
        bl    fat_ensure_mounted
        cmp   r0, #0
        bne   9f
        mov   r0, r4
        mov   r1, r5
        mov   r2, sp
        bl    fat_name_to_83
        cmp   r0, #0
        bne   9f
        mov   r0, sp
        adds  r1, sp, #12
        bl    fat_find_entry
        cmp   r0, #0
        bne   8f
        ldr   r0, [sp, #12 + 16]        /* attr */
        movs  r1, #0
        add   sp, sp, #36
        pop   {r4, r5, pc}
8:      movs  r0, #0
        mov   r1, #-38
        add   sp, sp, #36
        pop   {r4, r5, pc}
9:      movs  r0, #0
        mov   r1, #-37
        add   sp, sp, #36
        pop   {r4, r5, pc}

    .ltorg
