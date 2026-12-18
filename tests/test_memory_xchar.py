"""
Automated Live Hardware Test Suite for ANS Forth 94 / Forth 2012
MEMORY (3/3 Base) & Forth 2012 XCHAR (10/10 Base) + XCHAR-EXT (11/11 Ext).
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

    def send(self, line: str, wait_sec: float = 0.2) -> str:
        self.ser.reset_input_buffer()
        self.ser.write((line + "\r\n").encode("utf-8"))
        time.sleep(wait_sec)
        data = b""
        deadline = time.time() + 1.5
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


def expect(ft: ForthTester, cmd: str, expected: str, label: str, wait_sec: float = 0.2) -> None:
    out = ft.send(cmd, wait_sec=wait_sec)
    if expected not in out:
        print(f"[FAIL] {label}\n  CMD: {cmd}\n  EXP: {expected!r}\n  GOT: {out!r}")
        sys.exit(1)
    print(f"[PASS] {label}")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", default="/dev/ttyUSB0")
    parser.add_argument("--board", default="p407", choices=["p407", "e407", "g474"])
    args = parser.parse_args()

    ft = ForthTester(args.port)
    ft.connect()

    try:
        ft.send("ABORT", wait_sec=0.2)

        # ==================== MEMORY (3/3) ====================
        expect(ft, ': T-M1 S" MEMORY-ALLOC" ENVIRONMENT? . . ; T-M1', "-1 -1 ", "ENVIRONMENT? MEMORY-ALLOC -> TRUE TRUE")
        expect(ft, "VARIABLE P1 VARIABLE P2", "ok", "Define pointer vars")
        expect(ft, "64 ALLOCATE . DUP P1 ! 3 AND .", "0 0 ", "ALLOCATE 64B succeeds and is 4-byte aligned")
        expect(ft, "12345678 P1 @ ! P1 @ @ .", "12345678 ", "Heap block read/write")
        expect(ft, "P1 @ FREE .", "0 ", "FREE succeeds (ior=0)")
        expect(ft, "P1 @ FREE .", "-60 ", "Double FREE returns -60")
        expect(ft, "0 FREE .", "-60 ", "FREE invalid addr returns -60")

        # Coalescing test: 6000 + 6000 -> free both -> allocate 12000
        expect(ft, "6000 ALLOCATE . P1 ! 6000 ALLOCATE . P2 !", "0 0 ", "Allocate two 6000B blocks")
        expect(ft, "P1 @ FREE . P2 @ FREE .", "0 0 ", "Free both 6000B blocks (coalesce)")
        expect(ft, "12000 ALLOCATE . P1 ! P1 @ FREE .", "0 0 ", "Allocate 12000B proves coalescing")

        # RESIZE: shrink, grow in-place, grow with relocation, and OOM failure
        expect(ft, "32 ALLOCATE . P1 ! 64 ALLOCATE . P2 !", "0 0 ", "Allocate P1(32) + P2(64)")
        expect(ft, "987654321 P1 @ !  P1 @ 16 RESIZE . P1 !  P1 @ @ .", "0 987654321 ", "RESIZE shrink preserves data")
        expect(ft, "P1 @ 128 RESIZE . P1 !  P1 @ @ .", "0 987654321 ", "RESIZE grow with relocation preserves data")
        expect(ft, "P1 @ 30000 RESIZE . P1 @ = .", "-61 -1 ", "RESIZE OOM returns -61 and keeps original addr")
        expect(ft, "P1 @ FREE . P2 @ FREE .", "0 0 ", "Free remaining blocks")
        expect(ft, "30000 ALLOCATE . .", "-59 0 ", "ALLOCATE OOM returns (0 -59)")

        # ==================== XCHAR (10/10) & XCHAR-EXT (11/11) ====================
        expect(ft, ': T-X1 S" XCHAR" ENVIRONMENT? . . ; T-X1', "-1 -1 ", "ENVIRONMENT? XCHAR -> TRUE TRUE")
        expect(ft, ': T-X2 S" XCHAR-EXT" ENVIRONMENT? . . ; T-X2', "-1 -1 ", "ENVIRONMENT? XCHAR-EXT -> TRUE TRUE")

        # XC-SIZE across 1, 2, 3, 4 byte UTF-8 code points
        expect(ft, "HEX 41 XC-SIZE . E9 XC-SIZE . 20AC XC-SIZE . 1F600 XC-SIZE . DECIMAL", "1 2 3 4 ", "XC-SIZE for 1/2/3/4-byte UTF-8")

        # XC!+ and XC@+ roundtrip for 1, 2, 3, 4 byte UTF-8
        expect(ft, "CREATE XBUF 32 ALLOT", "ok", "Create XBUF")
        expect(ft, "HEX 41 XBUF XC!+ E9 SWAP XC!+ 20AC SWAP XC!+ 1F600 SWAP XC!+ XBUF - . DECIMAL", "A ", "XC!+ encodes 1+2+3+4 = 10 bytes")
        expect(ft, "HEX XBUF XC@+ . XC@+ . XC@+ . XC@+ . DROP DECIMAL", "41 E9 20AC 1F600 ", "XC@+ decodes 1/2/3/4-byte UTF-8")

        # X-SIZE, XCHAR+, XCHAR-
        expect(ft, "XBUF 10 X-SIZE . XBUF XCHAR+ 9 X-SIZE . XBUF XCHAR+ XCHAR+ 7 X-SIZE .", "1 2 3 ", "X-SIZE and XCHAR+ step UTF-8")
        expect(ft, "XBUF 10 + XCHAR- XCHAR- XCHAR- XCHAR- XBUF = .", "-1 ", "XCHAR- steps backward 4 chars to start")

        # XC!+? (fits vs too small)
        expect(ft, "HEX 20AC XBUF 2 XC!+? . . DROP  20AC XBUF 3 XC!+? . . DROP DECIMAL", "0 2 -1 0 ", "XC!+? checks buffer capacity")

        # XC, (compile UTF-8 into dictionary)
        expect(ft, "HEX HERE 20AC XC, XC@+ . DROP DECIMAL", "20AC ", "XC, compiles UTF-8 into dictionary")

        # +X/STRING and X\STRING-
        expect(ft, "HEX 41 XBUF XC!+ E9 SWAP XC!+ 20AC SWAP XC!+ DROP DECIMAL", "ok", "Populate 6-byte UTF-8 (A, e-acute, Euro)")
        expect(ft, "XBUF 6 +X/STRING NIP .", "5 ", "+X/STRING trims 1-byte 'A'")
        expect(ft, "XBUF 6 +X/STRING +X/STRING NIP .", "3 ", "+X/STRING trims 2-byte 'e-acute'")
        expect(ft, "XBUF 6 X\\STRING- NIP .", "3 ", "X\\STRING- trims 3-byte Euro")

        # -TRAILING-GARBAGE
        expect(ft, "XBUF 6 -TRAILING-GARBAGE NIP .", "6 ", "-TRAILING-GARBAGE keeps valid 6B UTF-8")
        expect(ft, "XBUF 5 -TRAILING-GARBAGE NIP .", "3 ", "-TRAILING-GARBAGE strips truncated 2-of-3B Euro")

        # XC-WIDTH and X-WIDTH
        expect(ft, "HEX 41 XC-WIDTH . 0301 XC-WIDTH . 4E2D XC-WIDTH . 1F600 XC-WIDTH . DECIMAL", "1 0 2 2 ", "XC-WIDTH (ASCII=1, comb=0, CJK=2, emoji=2)")
        expect(ft, "HEX 41 XBUF XC!+ 4E2D SWAP XC!+ 1F600 SWAP XC!+ XBUF - XBUF SWAP X-WIDTH . DECIMAL", "5 ", "X-WIDTH('A' + CJK + emoji) = 1+2+2 = 5")

        # XHOLD inside <# ... #> (8364 = U+20AC Euro sign)
        expect(ft, ": T-XH 42. <# #S 8364 XHOLD #> TYPE ; T-XH", "\u20ac42", "XHOLD prepends UTF-8 Euro sign")

        # XEMIT emits real UTF-8 Euro sign over UART
        expect(ft, "HEX 20AC XEMIT DECIMAL", "\u20ac", "XEMIT outputs UTF-8 Euro sign")

        # XKEY? and EKEY>XCHAR
        expect(ft, "XKEY? .", "0 ", "XKEY? false when idle")
        expect(ft, "HEX 20AC EKEY>XCHAR . .  200000 EKEY>XCHAR . . DECIMAL", "-1 20AC 0 200000 ", "EKEY>XCHAR validates Unicode range")

        # PARSE
        expect(ft, ": T-P [CHAR] , PARSE TYPE ; T-P hello,world", "hello", "PARSE extracts comma-delimited token")

        expect(ft, "DEPTH .", "0 ", "Stack clean (DEPTH=0)")

        print("\n=== ALL 100% MEMORY (3/3) & XCHAR (21/21) HARDWARE TESTS PASSED! ===")
    finally:
        ft.disconnect()


if __name__ == "__main__":
    main()
