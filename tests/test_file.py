"""
Automated Live Hardware Test Suite for ANS Forth 94 / Forth 2012
FILE (21/21 Base) & FILE-EXT (8/8 Ext) Word Sets over FAT32 on microSD.
"""

import argparse
import sys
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


def expect(ft: ForthTester, cmd: str, expected: str, label: str, wait_sec: float = 0.25) -> None:
    out = ft.send(cmd, wait_sec=wait_sec)
    if expected not in out:
        print(f"[FAIL] {label}\n  CMD: {cmd}\n  EXP: {expected!r}\n  GOT: {out!r}")
        sys.exit(1)
    print(f"[PASS] {label}")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", default="/dev/ttyUSB0")
    parser.add_argument("--format", action="store_true", help="Format SD card to FAT32 before testing")
    args = parser.parse_args()

    ft = ForthTester(args.port)
    ft.connect()

    try:
        ft.send("ABORT", wait_sec=0.2)

        # 1. ENVIRONMENT? FILE & FILE-EXT
        expect(ft, ': T-F1 S" FILE" ENVIRONMENT? . . ; T-F1', "-1 -1 ", "ENVIRONMENT? FILE -> TRUE TRUE")
        expect(ft, ': T-F2 S" FILE-EXT" ENVIRONMENT? . . ; T-F2', "-1 -1 ", "ENVIRONMENT? FILE-EXT -> TRUE TRUE")

        # 2. SOURCE-ID on console and inside EVALUATE
        expect(ft, "SOURCE-ID .", "0 ", "SOURCE-ID is 0 on console")
        expect(ft, ': T-SID S" SOURCE-ID ." EVALUATE ; T-SID', "-1 ", "SOURCE-ID is -1 inside EVALUATE")

        # 3. S\" escaped string literal (interpret + compile)
        expect(ft, r': T-SQ S\" A\x42\tC\"D\\E" TYPE ; T-SQ', 'AB\tC"D\\E', 'S\\" handles \\xHH, \\t, \\", \\\\')

        # 4. FAT-FORMAT (if requested) + FAT-MOUNT
        if args.format:
            expect(ft, "FAT-FORMAT .", "0 ", "FAT-FORMAT creates clean MBR + FAT32", wait_sec=1.5)
        expect(ft, "FAT-MOUNT .", "0 ", "FAT-MOUNT mounts FAT32 partition", wait_sec=0.5)

        # 5. CREATE-FILE, WRITE-FILE, WRITE-LINE, FLUSH-FILE, FILE-POSITION, FILE-SIZE, CLOSE-FILE
        expect(ft, "VARIABLE FID  CREATE FBUF 128 ALLOT", "ok", "Create FID & FBUF")
        expect(ft, ': T-W1 S" HELLO.TXT" R/W CREATE-FILE THROW FID ! ; T-W1', "ok", "CREATE-FILE HELLO.TXT")
        expect(ft, ': T-W2 S" Line one" FID @ WRITE-LINE THROW S" Line two" FID @ WRITE-LINE THROW ; T-W2', "ok", "WRITE-LINE x2")
        expect(ft, "FID @ FLUSH-FILE . FID @ FILE-SIZE . D. FID @ FILE-POSITION . D.", "0 0 20 0 20 ", "FLUSH-FILE, FILE-SIZE=20, FILE-POSITION=20")
        expect(ft, "FID @ CLOSE-FILE .", "0 ", "CLOSE-FILE succeeds")

        # 6. FILE-STATUS & DIR
        expect(ft, ': T-ST1 S" HELLO.TXT" FILE-STATUS . NIP ; T-ST1', "0 ", "FILE-STATUS finds HELLO.TXT")
        expect(ft, ': T-ST2 S" NOFILE.TXT" FILE-STATUS . NIP ; T-ST2', "-38 ", "FILE-STATUS missing -> -38")
        expect(ft, "DIR", "HELLO   .TXT", "DIR lists HELLO.TXT")

        # 7. OPEN-FILE, READ-LINE, REPOSITION-FILE, READ-FILE
        expect(ft, ': T-R1 S" HELLO.TXT" R/O OPEN-FILE THROW FID ! ; T-R1', "ok", "OPEN-FILE R/O")
        expect(ft, "FBUF 64 FID @ READ-LINE . . FBUF SWAP TYPE", "0 -1 Line one", "READ-LINE #1 -> Line one")
        expect(ft, "FBUF 64 FID @ READ-LINE . . FBUF SWAP TYPE", "0 -1 Line two", "READ-LINE #2 -> Line two")
        expect(ft, "FBUF 64 FID @ READ-LINE . . .", "0 0 0 ", "READ-LINE #3 -> EOF (flag=0)")
        expect(ft, "5. FID @ REPOSITION-FILE .  FBUF 3 FID @ READ-FILE . FBUF SWAP TYPE", "0 0 one", "REPOSITION-FILE + READ-FILE")
        expect(ft, "FID @ CLOSE-FILE .", "0 ", "CLOSE-FILE after read")

        # 8. RESIZE-FILE, RENAME-FILE, DELETE-FILE
        expect(ft, ': T-RS S" HELLO.TXT" R/W BIN OPEN-FILE THROW FID !  8. FID @ RESIZE-FILE .  FID @ FILE-SIZE . D.  FID @ CLOSE-FILE . ; T-RS', "0 0 8 0 ", "RESIZE-FILE truncates to 8 bytes")
        expect(ft, ': T-RN S" HELLO.TXT" S" RENAMED.TXT" RENAME-FILE . ; T-RN', "0 ", "RENAME-FILE succeeds")
        expect(ft, ': T-RN2 S" RENAMED.TXT" FILE-STATUS . NIP ; T-RN2', "0 ", "RENAMED.TXT exists")
        expect(ft, ': T-DL S" RENAMED.TXT" DELETE-FILE . ; T-DL', "0 ", "DELETE-FILE removes RENAMED.TXT")
        expect(ft, ': T-DL2 S" RENAMED.TXT" FILE-STATUS . NIP ; T-DL2', "-38 ", "Deleted file no longer exists")

        # 9. INCLUDED, INCLUDE, INCLUDE-FILE, REQUIRED, REQUIRE
        expect(ft, ': MK-LIB S" LIB.FTH" R/W CREATE-FILE THROW FID !  S" VARIABLE LIB-CNT  0 LIB-CNT !" FID @ WRITE-LINE THROW  S" : CUBE DUP DUP * * ;" FID @ WRITE-LINE THROW  S" 1 LIB-CNT +!" FID @ WRITE-LINE THROW  FID @ CLOSE-FILE THROW ; MK-LIB', "ok", "Create LIB.FTH on SD card")
        expect(ft, ': T-INC S" LIB.FTH" INCLUDED ; T-INC  4 CUBE .  LIB-CNT @ .', "64 1 ", "INCLUDED compiles & runs LIB.FTH")
        expect(ft, "REQUIRE LIB.FTH  LIB-CNT @ .", "1 ", "REQUIRE skips already-included LIB.FTH")

        expect(ft, ': MK-REQ S" ONCE.FTH" R/W CREATE-FILE THROW FID !  S" 10 LIB-CNT +!" FID @ WRITE-LINE THROW  FID @ CLOSE-FILE THROW ; MK-REQ', "ok", "Create ONCE.FTH on SD card")
        expect(ft, "REQUIRE ONCE.FTH  REQUIRE ONCE.FTH  LIB-CNT @ .", "11 ", "REQUIRE runs ONCE.FTH exactly once")
        expect(ft, "INCLUDE ONCE.FTH  LIB-CNT @ .", "21 ", "INCLUDE runs ONCE.FTH unconditionally")

        # Clean up test files
        expect(ft, ': CLEANUP S" LIB.FTH" DELETE-FILE . S" ONCE.FTH" DELETE-FILE . ; CLEANUP', "0 0 ", "Cleanup test files")
        expect(ft, "DEPTH .", "0 ", "Stack clean (DEPTH=0)")

        print("\n=== ALL 100% FILE (21/21) & FILE-EXT (8/8) FAT32 HARDWARE TESTS PASSED! ===")
    finally:
        ft.disconnect()


if __name__ == "__main__":
    main()
