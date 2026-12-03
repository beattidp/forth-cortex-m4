/* forth_block.inc -- Forth 2012 BLOCK & BLOCK-EXT Word Sets (14/14 = 100%)
 *
 * 4-Slot 4 KB LRU Block Cache in SRAM:
 *   0x20015FC0 - 0x20015FFF : 4 x 16-byte descriptors
 *       +0 : blk_num  (Forth block number u)
 *       +4 : flags    (bit 0 = 1 VALID, bit 1 = 2 DIRTY)
 *       +8 : age      (monotonic LRU tick)
 *      +12 : buf_addr (0x20016000 + slot * 1024)
 *   0x20016000 - 0x20016FFF : 4 x 1024-byte block buffers
 *
 * Vectored Block I/O ('BLK-READ, 'BLK-WRITE):
 *   Default backend maps Forth block u (1024 B) to 2 x 512 B SD sectors at:
 *     LBA0 = BLOCK-OFFSET @ + (u * 2),  LBA1 = LBA0 + 1
 *   Can be redirected to a filesystem block-file (e.g. FAT32 BLOCKS.FB)
 *   without modifying any BLOCK/BLOCK-EXT/EDITOR code.
 */

    .equ BLK_DESC_BASE, 0x20015FC0
    .equ BLK_BUF_BASE,  0x20016000
    .equ BLK_NUM_SLOTS, 4

/* ===================================================================
 * Default Raw-SD Block I/O Backend
 * =================================================================== */

/* (SD-ENSURE) ( -- ) Auto-initialize SD card if not yet initialized */
    head SD_ENSURE, "(SD-ENSURE)", docolon
        .long SD_STATE_WORD, DUP, ZEROEQUAL, QBRANCH, 1f
        .long DROP, LIT, -37, THROW_WORD
1:      .long FETCH, LIT, 0x53444F4B, EQUAL, QBRANCH, 2f
        .long EXIT
2:      .long SD_INIT_WORD, QBRANCH, 3f
        .long LIT, -37, THROW_WORD
3:      .long EXIT

/* (SD-BLK-READ) ( addr blk -- ior ) Read 1024-byte Forth block (2 SD sectors) */
    head SD_BLK_READ, "(SD-BLK-READ)", docolon
        .long SD_ENSURE
        .long TWOSTAR, BLKOFF_WORD, FETCH, PLUS   /* addr lba0 */
        .long TWODUP, SD_READ_WORD, QDUP, QBRANCH, 1f
        .long NIP, NIP, EXIT
1:      .long ONEPLUS, SWOP, LIT, 512, PLUS, SWOP, SD_READ_WORD, EXIT

/* (SD-BLK-WRITE) ( addr blk -- ior ) Write 1024-byte Forth block (2 SD sectors) */
    head SD_BLK_WRITE, "(SD-BLK-WRITE)", docolon
        .long SD_ENSURE
        .long TWOSTAR, BLKOFF_WORD, FETCH, PLUS   /* addr lba0 */
        .long TWODUP, SD_WRITE_WORD, QDUP, QBRANCH, 1f
        .long NIP, NIP, EXIT
1:      .long ONEPLUS, SWOP, LIT, 512, PLUS, SWOP, SD_WRITE_WORD, EXIT

/* ===================================================================
 * 4-Slot LRU Cache Helpers
 * =================================================================== */

/* (BLK-DESC) ( i -- desc ) Descriptor address for slot i (0..3) */
    head BLK_DESC, "(BLK-DESC)", docolon
        .long LIT, 4, LSHIFT, LIT, BLK_DESC_BASE, PLUS, EXIT

/* (BLK-BUF) ( i -- addr ) Buffer address for slot i (0..3) */
    head BLK_BUF, "(BLK-BUF)", docolon
        .long LIT, 10, LSHIFT, LIT, BLK_BUF_BASE, PLUS, EXIT

/* (BLK-TICK) ( -- age ) Increment and return monotonic LRU counter */
    head BLK_TICK, "(BLK-TICK)", docolon
        .long BLKAGE_WORD, FETCH, ONEPLUS, DUP, BLKAGE_WORD, STORE, EXIT

/* (BLK-FLUSH-DESC) ( desc -- ) Write back slot if VALID and DIRTY */
    head BLK_FLUSH_DESC, "(BLK-FLUSH-DESC)", docolon
        .long DUP, CELLPLUS, FETCH, LIT, 3, ANDD, LIT, 3, EQUAL, QBRANCH, 2f
        .long DUP, LIT, 12, PLUS, FETCH           /* desc buf */
        .long OVERR, FETCH                        /* desc buf blk */
        .long BLK_WR_XT, FETCH, EXECUTE, QBRANCH, 1f
        .long DROP, LIT, -37, THROW_WORD
1:      .long LIT, 1, SWOP, CELLPLUS, STORE, EXIT /* clear DIRTY, keep VALID */
2:      .long DROP, EXIT

/* (BLK-FIND) ( u -- desc true | false ) Search cache for valid block u */
    head BLK_FIND, "(BLK-FIND)", docolon
        .long LIT, BLK_NUM_SLOTS, LIT, 0, XDO
1:      .long II, BLK_DESC
        .long DUP, CELLPLUS, FETCH, LIT, 1, ANDD, QBRANCH, 2f
        .long TWODUP, FETCH, EQUAL, QBRANCH, 2f
        .long NIP, LIT, -1, UNLOOP_WORD, EXIT
2:      .long DROP
        .long XLOOP, 1b
        .long DROP, LIT, 0, EXIT

/* (BLK-VICTIM) ( -- desc ) Return a free slot or evict & flush LRU slot */
    head BLK_VICTIM, "(BLK-VICTIM)", docolon
        /* Pass 1: look for any unused (VALID == 0) slot */
        .long LIT, BLK_NUM_SLOTS, LIT, 0, XDO
1:      .long II, BLK_DESC
        .long DUP, CELLPLUS, FETCH, LIT, 1, ANDD, ZEROEQUAL, QBRANCH, 2f
        .long II, BLK_BUF, OVERR, LIT, 12, PLUS, STORE
        .long UNLOOP_WORD, EXIT
2:      .long DROP
        .long XLOOP, 1b
        /* Pass 2: all 4 slots valid -> pick slot with smallest age (LRU) */
        .long LIT, 0, BLK_DESC                    /* best_desc = slot 0 */
        .long LIT, BLK_NUM_SLOTS, LIT, 1, XDO
3:      .long II, BLK_DESC                        /* best cand */
        .long OVERR, LIT, 8, PLUS, FETCH          /* best cand best_age */
        .long OVERR, LIT, 8, PLUS, FETCH          /* best cand best_age cand_age */
        .long SWOP, ULESS, QBRANCH, 4f            /* cand_age < best_age? */
        .long NIP, BRANCH, 5f
4:      .long DROP
5:      .long XLOOP, 3b
        /* Flush victim if dirty, then return it */
        .long DUP, BLK_FLUSH_DESC, EXIT

/* ===================================================================
 * Forth 2012 BLOCK & BLOCK-EXT Words
 * =================================================================== */

/* EMPTY-BUFFERS ( -- ) Unassign all block buffers without saving */
    head EMPTY_BUFFERS, "EMPTY-BUFFERS", docolon
        .long LIT, BLK_NUM_SLOTS, LIT, 0, XDO
1:      .long LIT, 0, II, BLK_DESC, DUP, TOR, STORE
        .long LIT, 0, RFROM, CELLPLUS, STORE
        .long XLOOP, 1b
        .long LIT, 0, CURBUF_WORD, STORE, EXIT

/* BUFFER ( u -- a-addr ) Assign a cache buffer to block u without reading */
    head BUFFER_WORD, "BUFFER", docolon
        .long DUP, BLK_FIND, QBRANCH, 1f
        /* Cache hit: stack is u desc */
        .long NIP
        .long BLK_TICK, OVERR, LIT, 8, PLUS, STORE
        .long DUP, CURBUF_WORD, STORE
        .long LIT, 12, PLUS, FETCH, EXIT
1:      /* Cache miss: stack is u */
        .long BLK_VICTIM                          /* u desc */
        .long SWOP, OVERR, STORE                  /* desc.blk_num = u */
        .long LIT, 1, OVERR, CELLPLUS, STORE      /* desc.flags = VALID (clean) */
        .long BLK_TICK, OVERR, LIT, 8, PLUS, STORE
        .long DUP, CURBUF_WORD, STORE
        .long LIT, 12, PLUS, FETCH, EXIT

/* BLOCK ( u -- a-addr ) Return buffer containing block u (reading from SD on miss) */
    head BLOCK_WORD, "BLOCK", docolon
        .long DUP, BLK_FIND, QBRANCH, 1f
        /* Cache hit: stack is u desc */
        .long NIP
        .long BLK_TICK, OVERR, LIT, 8, PLUS, STORE
        .long DUP, CURBUF_WORD, STORE
        .long LIT, 12, PLUS, FETCH, EXIT
1:      /* Cache miss: allocate via BUFFER, then read via 'BLK-READ */
        .long DUP, BUFFER_WORD                    /* u buf */
        .long DUP, ROT                            /* buf buf u */
        .long BLK_RD_XT, FETCH, EXECUTE, QBRANCH, 2f
        /* Read error: invalidate slot and THROW -37 */
        .long LIT, 0, CURBUF_WORD, FETCH, CELLPLUS, STORE
        .long DROP, LIT, -37, THROW_WORD
2:      .long EXIT

/* UPDATE ( -- ) Mark most recently referenced block buffer as dirty */
    head UPDATE_WORD, "UPDATE", docolon
        .long CURBUF_WORD, FETCH, QDUP, QBRANCH, 1f
        .long CELLPLUS, DUP, FETCH, LIT, 2, ORR_WORD, SWOP, STORE
1:      .long EXIT

/* SAVE-BUFFERS ( -- ) Write all updated block buffers to mass storage */
    head SAVE_BUFFERS, "SAVE-BUFFERS", docolon
        .long LIT, BLK_NUM_SLOTS, LIT, 0, XDO
1:      .long II, BLK_DESC, BLK_FLUSH_DESC
        .long XLOOP, 1b
        .long EXIT

/* FLUSH ( -- ) Save all updated buffers and unassign all buffers */
    head FLUSH_WORD, "FLUSH", docolon
        .long SAVE_BUFFERS, EMPTY_BUFFERS, EXIT

/* LOAD ( i*x u -- j*x ) Interpret Forth source from block u */
    head LOAD_WORD, "LOAD", docolon
        .long TICKSOURCE, TWOFETCH, TOR, TOR
        .long TOIN, FETCH, TOR
        .long BLK_WORD, FETCH, TOR
        .long DUP, BLK_WORD, STORE
        .long BLOCK_WORD, LIT, 1024
        .long LIT, INTERPRET, CATCH_WORD
        .long RFROM, BLK_WORD, STORE
        .long RFROM, TOIN, STORE
        .long RFROM, RFROM, TICKSOURCE, TWOSTORE
        .long THROW_WORD, EXIT

/* THRU ( i*x u1 u2 -- j*x ) Load blocks u1 through u2 inclusive */
    head THRU_WORD, "THRU", docolon
        .long ONEPLUS, SWOP, XDO
1:      .long II, LOAD_WORD
        .long XLOOP, 1b
        .long EXIT

/* LIST ( u -- ) Display block u as 16 lines of 64 characters and set SCR */
    head LIST_WORD, "LIST", docolon
        .long DUP, SCR_WORD, STORE
        .long XSQUOTE
        .byte 6
        .ascii "Scr # "
        .balign 4
        .long TYPE, DUP, UDOT, CR_WORD
        .long BLOCK_WORD                          /* buf */
        .long LIT, 16, LIT, 0, XDO
1:      .long II, LIT, 10, LESS, QBRANCH, 2f
        .long SPACE_WORD
2:      .long II, UDOT
        .long XSQUOTE
        .byte 2
        .ascii "| "
        .balign 4
        .long TYPE
        .long DUP, II, LIT, 6, LSHIFT, PLUS, LIT, 64, TYPE
        .long CR_WORD
        .long XLOOP, 1b
        .long DROP, EXIT

/* REFILL ( -- flag ) Refill input buffer from next block or console */
    head REFILL_WORD, "REFILL", docolon
        .long BLK_WORD, FETCH, QBRANCH, 1f
        /* Block input: advance to next block */
        .long BLK_WORD, FETCH, ONEPLUS, DUP, BLK_WORD, STORE
        .long BLOCK_WORD, LIT, 1024, TICKSOURCE, TWOSTORE
        .long LIT, 0, TOIN, STORE, TRUE_WORD, EXIT
1:      /* Console vs EVALUATE */
        .long SOURCE, DROP, TIB_WORD, EQUAL, QBRANCH, 2f
        .long TIB_WORD, DUP, TIBSIZE_WORD, ACCEPT_WORD
        .long TICKSOURCE, TWOSTORE
        .long LIT, 0, TOIN, STORE, TRUE_WORD, EXIT
2:      .long FALSE_WORD, EXIT
