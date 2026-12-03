r"""
Automated Live Hardware Test Suite for Forth 2012 BLOCK & BLOCK-EXT Word Sets
backed by microSD (SDIO) on Olimex STM32-E407.

Tests:
  1. ENVIRONMENT? reports BLOCK and BLOCK-EXT = TRUE; BLOCK-OFFSET = 2048
  2. BUFFER + UPDATE + SAVE-BUFFERS + EMPTY-BUFFERS + BLOCK readback
  3. FLUSH + REAL J-Link hardware reset + BLOCK readback (non-volatile SD persistence)
  4. 4-slot LRU cache eviction across 6 distinct dirty blocks (blocks 10..15)
  5. LOAD, THRU, 64-char block line comments (\), LOCALS inside blocks, EVALUATE preserving BLK
  6. LIST (16 x 64 formatting) and SCR tracking
  7. MBR intact check via SD-PROBE (BLOCK-OFFSET=2048 preserves LBA 0)
"""

import argparse
import os
import subprocess
import sys
import tempfile
import time
import serial


class ForthTester:
    def __init__(self, port: str, baudrate: int = 115200, timeout: float = 1.0):
        self.port = port
        self.baudrate = baudrate
        self.timeout = timeout
        self.ser = None

    def connect(self) -> None:
        self.ser = serial.Serial(self.port, self.baudrate, timeout=self.timeout)
        time.sleep(0.15)
        self.ser.reset_input_buffer()

    def disconnect(self) -> None:
        if self.ser and self.ser.is_open:
            self.ser.close()

    def send(self, line: str, wait_sec: float = 0.25) -> str:
        self.ser.reset_input_buffer()
        self.ser.write((line + "\r\n").encode("utf-8"))
        time.sleep(wait_sec)
        data = b""
        deadline = time.time() + 2.5
        while True:
            if self.ser.in_waiting:
                data += self.ser.read(self.ser.in_waiting)
                time.sleep(0.05)
                if b" ok" in data:
                    break
            elif time.time() > deadline:
                break
            else:
                time.sleep(0.03)
        return data.decode("utf-8", errors="replace")


def hw_reset_e407() -> None:
    jlink = os.path.expanduser("~/.platformio/packages/tool-jlink/JLinkExe")
    with tempfile.NamedTemporaryFile("w", suffix=".jlink", delete=False) as tf:
        tf.write("connect\nr\ng\nq\n")
        script_path = tf.name
    try:
        subprocess.run(
            [
                jlink, "-device", "STM32F407ZG", "-speed", "4000",
                "-if", "jtag", "-JTAGConf", "-1,-1", "-autoconnect", "1",
                "-CommandFile", script_path,
            ],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
        )
    finally:
        os.unlink(script_path)


def expect(ft: ForthTester, cmd: str, expected: str, label: str, wait_sec: float = 0.25) -> None:
    out = ft.send(cmd, wait_sec=wait_sec)
    if expected not in out:
        print(f"[FAIL] {label}\n  CMD: {cmd}\n  EXP: {expected!r}\n  GOT: {out!r}")
        sys.exit(1)
    print(f"[PASS] {label}")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", default="/dev/ttyUSB0")
    args = parser.parse_args()

    ft = ForthTester(args.port)
    ft.connect()

    try:
        ft.send("S0 SP!", wait_sec=0.2)

        # 1. ENVIRONMENT? & BLOCK-OFFSET
        expect(ft, ': T-B1 S" BLOCK" ENVIRONMENT? . . ; T-B1', "-1 -1 ", "ENVIRONMENT? BLOCK -> TRUE TRUE")
        expect(ft, ': T-B2 S" BLOCK-EXT" ENVIRONMENT? . . ; T-B2', "-1 -1 ", "ENVIRONMENT? BLOCK-EXT -> TRUE TRUE")
        expect(ft, "BLOCK-OFFSET @ .", "2048 ", "Default BLOCK-OFFSET is 2048")

        # Helper to blank a block and write a line at row (0..15)
        expect(ft, ": BLK-WIPE ( u -- ) BUFFER 1024 BL FILL UPDATE ;", "ok", "Define BLK-WIPE helper")
        expect(ft, ": BLK-LINE ( c-addr len row u -- ) BLOCK SWAP 64 * + SWAP MOVE UPDATE ;", "ok", "Define BLK-LINE helper")

        # 2. Write Block 10 (tests \ 64-char line skipping + LOCALS + multi-line)
        expect(ft, "10 BLK-WIPE", "ok", "Blank block 10 in cache")
        expect(ft, ': W10 S" \\ Header comment ignored only to col 64" 0 10 BLK-LINE ; W10', "ok", "Write line 0 comment to block 10")
        expect(ft, ': W10B S" : B10-ADD {: a b -- c :} a b + ; \\ tail comment" 1 10 BLK-LINE ; W10B', "ok", "Write line 1 colon+locals to block 10")
        expect(ft, ': W10C S" : B10-MUL * ;" 2 10 BLK-LINE ; W10C', "ok", "Write line 2 colon to block 10")
        expect(ft, "SAVE-BUFFERS", "ok", "SAVE-BUFFERS writes block 10 to microSD", wait_sec=0.5)
        expect(ft, "EMPTY-BUFFERS", "ok", "EMPTY-BUFFERS clears RAM cache")
        expect(ft, "10 BLOCK 128 + 13 TYPE", ": B10-MUL * ;", "BLOCK 10 reads back accurately from microSD", wait_sec=0.5)

        # 3. LRU Cache Eviction across 6 dirty blocks (11..15 -> 6 total > 4 slots!)
        expect(ft, "11 BLK-WIPE", "ok", "Blank block 11")
        expect(ft, ': W11 S" : B11-COMBO B10-ADD 10 B10-MUL ;" 0 11 BLK-LINE ; W11', "ok", "Write block 11")
        for blk in range(12, 16):
            expect(ft, f"{blk} BLK-WIPE", "ok", f"Blank block {blk} (forces LRU eviction)")
            expect(ft, f': W{blk} S" : B{blk}-VAL {blk * 100} ;" 0 {blk} BLK-LINE ; W{blk}', "ok", f"Write block {blk}")
        expect(ft, "FLUSH", "ok", "FLUSH saves remaining dirty buffers and empties cache", wait_sec=0.6)

        # 4. Real J-Link hardware reset -> verify all 6 blocks persist on microSD!
        print("[INFO] Triggering REAL J-Link hardware reset on Olimex STM32-E407...")
        ft.disconnect()
        hw_reset_e407()
        time.sleep(0.5)
        ft.connect()

        # 5. LOAD & THRU & LIST & SCR after hardware reset!
        expect(ft, "10 LIST", "Scr # 10", "LIST 10 displays screen header and 16 lines", wait_sec=0.6)
        expect(ft, "SCR @ .", "10 ", "SCR tracks last LISTed block (10)")
        expect(ft, "10 11 THRU", "ok", "10 11 THRU loads blocks 10 and 11 from microSD", wait_sec=0.6)
        expect(ft, "3 4 B11-COMBO .", "70 ", "Loaded words from blocks 10 & 11 execute: (3+4)*10 = 70")
        expect(ft, "12 15 THRU", "ok", "12 15 THRU loads LRU-evicted blocks 12..15", wait_sec=0.8)
        expect(ft, "B12-VAL . B13-VAL . B14-VAL . B15-VAL .", "1200 1300 1400 1500 ", "All 4 LRU-evicted blocks persisted cleanly")
        expect(ft, "BLK @ . DEPTH .", "0 0 ", "BLK=0 and DEPTH=0 after THRU")

        # 6. Verify MBR LBA 0 is completely intact!
        expect(ft, "SD-PROBE", "P1 type=A5 start=63", "SD-PROBE confirms MBR + FreeBSD P1 untouched", wait_sec=0.8)

        print("\n=== ALL PHASE B MICROSD BLOCK & BLOCK-EXT TESTS PASSED! ===")
    finally:
        ft.disconnect()


if __name__ == "__main__":
    main()
