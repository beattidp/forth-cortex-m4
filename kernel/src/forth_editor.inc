/* forth_editor.inc -- VT100 16x64 Full-Screen Forth Block Editor
 *
 * Words:
 *   WIPE ( -- )     Fill current SCR block with spaces and mark UPDATE
 *   EDIT ( u -- )   Interactive VT100 full-screen editor for block u
 *
 * Keys inside EDIT:
 *   Arrows (ESC[A/B/C/D) : Move cursor within 16x64 screen
 *   Printable (32..126)  : Overwrite character at cursor, UPDATE, advance
 *   Backspace (8 / 127)  : Move left, erase char with BL, UPDATE
 *   Enter (13 / 10)      : Move to column 0 of next row
 *   Ctrl-S (19)          : SAVE-BUFFERS to microSD
 *   Ctrl-W (23)          : WIPE current block and redraw
 *   Ctrl-N (14)          : Next block (SCR + 1)
 *   Ctrl-P (16)          : Previous block (SCR - 1 if > 0)
 *   Ctrl-L (12)          : Full screen redraw
 *   Ctrl-Q (17)          : Exit editor cleanly to Forth REPL
 */

/* WIPE ( -- ) Blank current SCR block with spaces and mark UPDATE */
    head WIPE_WORD, "WIPE", docolon
        .long SCR_WORD, FETCH, BUFFER_WORD, LIT, 1024, BL_WORD, FILL
        .long UPDATE_WORD, EXIT

/* (ED-POS) ( -- ) Position VT100 cursor at current (ED-COL, ED-ROW) */
    head ED_POS, "(ED-POS)", docolon
        .long ED_COL, FETCH, LIT, 5, PLUS
        .long ED_ROW, FETCH, ONEPLUS
        .long AT_XY, EXIT

/* (ED-ADDR) ( -- c-addr ) Address of byte at (ED-COL, ED-ROW) in SCR block */
    head ED_ADDR, "(ED-ADDR)", docolon
        .long SCR_WORD, FETCH, BLOCK_WORD
        .long ED_ROW, FETCH, LIT, 6, LSHIFT, PLUS
        .long ED_COL, FETCH, PLUS, EXIT

/* (ED-DRAW) ( -- ) Full VT100 redraw of current SCR block */
    head ED_DRAW, "(ED-DRAW)", docolon
        .long PAGE_WORD
        /* Header row 0 */
        .long LIT, 0, LIT, 0, AT_XY
        .long XSQUOTE
        .byte 11
        .ascii "=== Block #"
        .balign 4
        .long TYPE
        .long SCR_WORD, FETCH, DOT_N
        .long XSQUOTE
        .byte 49
        .ascii " ===  ^S:Save ^W:Wipe ^N/^P:Blk ^L:Redraw ^Q:Quit"
        .balign 4
        .long TYPE
        /* 16 rows of 64 chars at screen rows 1..16 */
        .long SCR_WORD, FETCH, BLOCK_WORD        /* buf */
        .long LIT, 16, LIT, 0, XDO
1:      .long LIT, 0, II, ONEPLUS, AT_XY
        .long II, LIT, 10, LESS, QBRANCH, 2f
        .long SPACE_WORD
2:      .long II, UDOT
        .long XSQUOTE
        .byte 2
        .ascii "| "
        .balign 4
        .long TYPE
        .long DUP, II, LIT, 6, LSHIFT, PLUS, LIT, 64, TYPE
        .long XSQUOTE
        .byte 2
        .ascii " |"
        .balign 4
        .long TYPE
        .long XLOOP, 1b
        .long DROP
        .long ED_POS, EXIT

/* (ED-MSG) ( c-addr u -- ) Print status message on row 18 */
    head ED_MSG, "(ED-MSG)", docolon
        .long LIT, 0, LIT, 18, AT_XY
        .long TYPE
        .long LIT, 16, SPACES_WORD
        .long ED_POS, EXIT

/* (ED-ESC) ( -- ) Handle VT100 ESC [ A/B/C/D arrow keys */
    head ED_ESC, "(ED-ESC)", docolon
        .long KEY, LIT, '[', EQUAL, QBRANCH, 9f
        .long KEY
        /* Up: 'A' (65) */
        .long DUP, LIT, 'A', EQUAL, QBRANCH, 1f
        .long DROP, ED_ROW, FETCH, ONEMINUS, LIT, 0, MAX_WORD, ED_ROW, STORE
        .long ED_POS, EXIT
1:      /* Down: 'B' (66) */
        .long DUP, LIT, 'B', EQUAL, QBRANCH, 2f
        .long DROP, ED_ROW, FETCH, ONEPLUS, LIT, 15, MIN_WORD, ED_ROW, STORE
        .long ED_POS, EXIT
2:      /* Right: 'C' (67) */
        .long DUP, LIT, 'C', EQUAL, QBRANCH, 3f
        .long DROP, ED_COL, FETCH, ONEPLUS, LIT, 63, MIN_WORD, ED_COL, STORE
        .long ED_POS, EXIT
3:      /* Left: 'D' (68) */
        .long LIT, 'D', EQUAL, QBRANCH, 9f
        .long ED_COL, FETCH, ONEMINUS, LIT, 0, MAX_WORD, ED_COL, STORE
        .long ED_POS
9:      .long EXIT

/* EDIT ( u -- ) Open VT100 full-screen 16x64 editor on block u */
    head EDIT_WORD, "EDIT", docolon
        .long SCR_WORD, STORE
        .long LIT, 0, ED_ROW, STORE
        .long LIT, 0, ED_COL, STORE
        .long ED_DRAW
1:      .long KEY
        /* Ctrl-Q (17): quit */
        .long DUP, LIT, 17, EQUAL, QBRANCH, 2f
        .long DROP, LIT, 0, LIT, 19, AT_XY, CR_WORD, EXIT
2:      /* Ctrl-S (19): save */
        .long DUP, LIT, 19, EQUAL, QBRANCH, 3f
        .long DROP, SAVE_BUFFERS
        .long XSQUOTE
        .byte 6
        .ascii "Saved!"
        .balign 4
        .long ED_MSG, BRANCH, 1b
3:      /* Ctrl-W (23): wipe block */
        .long DUP, LIT, 23, EQUAL, QBRANCH, 4f
        .long DROP, WIPE_WORD
        .long LIT, 0, ED_ROW, STORE, LIT, 0, ED_COL, STORE
        .long ED_DRAW, BRANCH, 1b
4:      /* Ctrl-N (14): next block */
        .long DUP, LIT, 14, EQUAL, QBRANCH, 5f
        .long DROP, SCR_WORD, FETCH, ONEPLUS, SCR_WORD, STORE
        .long LIT, 0, ED_ROW, STORE, LIT, 0, ED_COL, STORE
        .long ED_DRAW, BRANCH, 1b
5:      /* Ctrl-P (16): previous block */
        .long DUP, LIT, 16, EQUAL, QBRANCH, 6f
        .long DROP, SCR_WORD, FETCH, DUP, ZEROGREATER, QBRANCH, 51f
        .long ONEMINUS, SCR_WORD, STORE, BRANCH, 52f
51:     .long DROP
52:     .long LIT, 0, ED_ROW, STORE, LIT, 0, ED_COL, STORE
        .long ED_DRAW, BRANCH, 1b
6:      /* Ctrl-L (12): redraw */
        .long DUP, LIT, 12, EQUAL, QBRANCH, 7f
        .long DROP, ED_DRAW, BRANCH, 1b
7:      /* ESC (27): VT100 arrow sequence */
        .long DUP, LIT, 27, EQUAL, QBRANCH, 8f
        .long DROP, ED_ESC, BRANCH, 1b
8:      /* Enter (13 or 10): next line col 0 */
        .long DUP, LIT, 13, EQUAL, OVERR, LIT, 10, EQUAL, ORR_WORD, QBRANCH, 9f
        .long DROP, LIT, 0, ED_COL, STORE
        .long ED_ROW, FETCH, ONEPLUS, LIT, 15, MIN_WORD, ED_ROW, STORE
        .long ED_POS, BRANCH, 1b
9:      /* Backspace (8 or 127) */
        .long DUP, LIT, 8, EQUAL, OVERR, LIT, 127, EQUAL, ORR_WORD, QBRANCH, 10f
        .long DROP, ED_COL, FETCH, ZEROGREATER, QBRANCH, 1b
        .long ED_COL, FETCH, ONEMINUS, ED_COL, STORE
        .long BL_WORD, ED_ADDR, CSTORE, UPDATE_WORD
        .long ED_POS, SPACE_WORD, ED_POS, BRANCH, 1b
10:     /* Printable ASCII (32..126) */
        .long DUP, LIT, 32, LIT, 127, WITHIN, QBRANCH, 11f
        .long DUP, ED_ADDR, CSTORE, UPDATE_WORD
        .long EMIT
        .long ED_COL, FETCH, ONEPLUS, DUP, LIT, 64, LESS, QBRANCH, 101f
        .long ED_COL, STORE, BRANCH, 1b
101:    .long DROP, LIT, 0, ED_COL, STORE
        .long ED_ROW, FETCH, ONEPLUS, LIT, 15, MIN_WORD, ED_ROW, STORE
        .long ED_POS, BRANCH, 1b
11:     .long DROP, BRANCH, 1b
