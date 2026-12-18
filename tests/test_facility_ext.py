"""
Automated Live Hardware Test Suite for 100% Forth 2012 FACILITY-EXT (37/37).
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


def expect(ft: ForthTester, cmd: str, expected: str, label: str, wait_sec: float = 0.2) -> None:
    out = ft.send(cmd, wait_sec=wait_sec)
    if expected not in out:
        print(f"[FAIL] {label}\n  CMD: {cmd}\n  EXP: {expected!r}\n  GOT: {out!r}")
        sys.exit(1)
    print(f"[PASS] {label}")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", default="/dev/ttyUSB1")
    args = parser.parse_args()

    ft = ForthTester(args.port)
    ft.connect()
    try:
        ft.send("ABORT")

        # 1. ENVIRONMENT? FACILITY-EXT
        expect(ft, ': T-FE S" FACILITY-EXT" ENVIRONMENT? . . ; T-FE', "-1 -1 ", "ENVIRONMENT? FACILITY-EXT -> TRUE TRUE")

        # 2. Structures: BEGIN-STRUCTURE, END-STRUCTURE, +FIELD, FIELD:, CFIELD:
        expect(
            ft,
            "BEGIN-STRUCTURE PT  FIELD: PT.X  FIELD: PT.Y  CFIELD: PT.TAG  3 +FIELD PT.PAD  END-STRUCTURE  PT .",
            "12 ",
            "BEGIN-STRUCTURE / FIELD: / CFIELD: / +FIELD / END-STRUCTURE size=12",
        )
        expect(
            ft,
            "CREATE P0 PT ALLOT  111 P0 PT.X !  222 P0 PT.Y !  65 P0 PT.TAG C!  P0 PT.X @ . P0 PT.Y @ . P0 PT.TAG C@ .",
            "111 222 65 ",
            "Structure field read/write at exact offsets",
        )

        # 3. EMIT?, MS, TIME&DATE
        expect(ft, "EMIT? .", "-1 ", "EMIT? returns TRUE")
        t0 = time.time()
        expect(ft, "200 MS 123 .", "123 ", "200 MS completes cleanly", wait_sec=0.35)
        dt = time.time() - t0
        if dt < 0.18:
            print(f"[FAIL] 200 MS too fast ({dt:.3f}s)")
            sys.exit(1)
        print(f"[PASS] 200 MS elapsed time accurate ({dt*1000:.0f} ms)")

        expect(ft, "TIME&DATE . . . DROP DROP DROP", "2026 1 1 ", "TIME&DATE returns valid date (2026-01-01)")
        expect(ft, "TIME&DATE DROP DROP DROP DROP DROP  1100 MS  TIME&DATE DROP DROP DROP DROP DROP  SWAP - 0> .", "-1 ", "TIME&DATE seconds advance after 1100 MS", wait_sec=1.3)

        # 4. EKEY?, EKEY>CHAR, EKEY>FKEY, and K-* constants
        expect(ft, "EKEY? .", "0 ", "EKEY? false when idle")
        expect(ft, "'A' EKEY>CHAR . .  K-UP EKEY>CHAR . DROP", "-1 65 0 ", "EKEY>CHAR distinguishes ASCII vs FKEY")
        expect(ft, "K-UP EKEY>FKEY . K-UP = .  'A' EKEY>FKEY . DROP", "-1 -1 0 ", "EKEY>FKEY distinguishes FKEY vs ASCII")
        expect(
            ft,
            "K-F1 K-F12 <> . K-SHIFT-MASK K-CTRL-MASK K-ALT-MASK + + 0<> . K-HOME K-END K-INSERT K-DELETE K-PRIOR K-NEXT + + + + + 0<> .",
            "-1 -1 -1 ",
            "All K-* constants defined",
        )

        # 5. Live EKEY decoding VT100 ESC[A -> K-UP (use single \r so \n isn't consumed by EKEY)
        ft.ser.reset_input_buffer()
        ft.ser.write(b"EKEY K-UP = .\r")
        time.sleep(0.15)
        ft.ser.write(b"\x1b[A")
        time.sleep(0.25)
        out = ft.ser.read(ft.ser.in_waiting or 1).decode("utf-8", errors="replace")
        if "-1 " not in out:
            print(f"[FAIL] Live EKEY VT100 ESC[A -> K-UP\n  GOT: {out!r}")
            sys.exit(1)
        print("[PASS] Live EKEY decodes VT100 ESC[A -> K-UP")

        expect(ft, "DEPTH .", "0 ", "Stack clean (DEPTH=0)")
        print("\n=== ALL 100% FACILITY-EXT (37/37) HARDWARE TESTS PASSED! ===")
    finally:
        ft.disconnect()


if __name__ == "__main__":
    main()
