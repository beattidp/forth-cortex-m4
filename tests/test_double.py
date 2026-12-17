"""
Automated Live Hardware Test Suite for ANS Forth 94 / Forth 2012
DOUBLE (20/20 Base) & DOUBLE-EXT (3/3 Ext) Word Sets.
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


def hw_reset(board: str) -> None:
    if board in ("e407", "p407"):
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
        ft.send("FLASH-RESET", wait_sec=0.8)

        # 1. ENVIRONMENT? DOUBLE & DOUBLE-EXT
        expect(ft, ': T-D1 S" DOUBLE" ENVIRONMENT? . . ; T-D1', "-1 -1 ", "ENVIRONMENT? DOUBLE -> TRUE TRUE")
        expect(ft, ': T-D2 S" DOUBLE-EXT" ENVIRONMENT? . . ; T-D2', "-1 -1 ", "ENVIRONMENT? DOUBLE-EXT -> TRUE TRUE")

        # 2. Double-cell literals (trailing '.') & D. / D.R
        expect(ft, "100000000000. D.", "100000000000 ", "64-bit literal 100000000000. and D.")
        expect(ft, "-100000000000. D.", "-100000000000 ", "Negative 64-bit literal -100000000000. and D.")
        expect(ft, "42. 6 D.R", "    42", "D.R right-justifies to width 6")

        # 3. Arithmetic & Shifts (D+, D-, DNEGATE, DABS, D2*, D2/, M+, M*/, D>S)
        expect(ft, "100000000000. 23456789012. D+ D.", "123456789012 ", "64-bit D+")
        expect(ft, "100000000000. 1. D- D.", "99999999999 ", "64-bit D-")
        expect(ft, "-5000000000. DABS D.", "5000000000 ", "64-bit DABS")
        expect(ft, "3000000000. D2* D.", "6000000000 ", "64-bit D2* (crosses 32-bit boundary)")
        expect(ft, "-6000000000. D2/ D.", "-3000000000 ", "64-bit signed D2/")
        expect(ft, "100000000000. DNEGATE D.", "-100000000000 ", "64-bit DNEGATE")
        expect(ft, "4294967295. 1 M+ D.", "4294967296 ", "M+ crosses 32-bit carry")
        expect(ft, "1000000000000000000. 1000 500 M*/ D.", "2000000000000000000 ", "M*/ 96-bit intermediate (>2^64)")
        expect(ft, "-1000000000000. 3 2 M*/ D. 1000000000000. -3 2 M*/ D. -1000000000000. -3 2 M*/ D.", "-1500000000000 -1500000000000 1500000000000 ", "M*/ signed combinations")
        expect(ft, "12345. D>S .", "12345 ", "D>S")

        # 4. Comparisons (D0=, D0<, D=, D<, DU<, DMIN, DMAX)
        expect(ft, "0. D0= . 1. D0= . -1. D0< . 1. D0< .", "-1 0 -1 0 ", "D0= and D0<")
        expect(ft, "5000000000. 5000000000. D= . 5000000000. 5000000001. D= .", "-1 0 ", "D=")
        expect(ft, "-10. 10. D< . 10. -10. D< .", "-1 0 ", "D< signed")
        expect(ft, "10. -10. DU< . -10. 10. DU< .", "-1 0 ", "DU< unsigned (10 < 0xFFFFFFF6)")
        expect(ft, "5000000000. -5000000000. DMIN D. 5000000000. -5000000000. DMAX D.", "-5000000000 5000000000 ", "DMIN and DMAX")

        # 5. 2ROT
        expect(ft, "1 2 3 4 5 6 2ROT . . . . . .", "2 1 6 5 4 3 ", "2ROT reorders (1 2 3 4 5 6 -> 3 4 5 6 1 2)")

        # 6. Defining words: 2CONSTANT, 2VARIABLE, 2VALUE + TO, 2LITERAL
        expect(ft, "100000000000. 2CONSTANT BIGK  BIGK D.", "100000000000 ", "2CONSTANT")
        expect(ft, "2VARIABLE DV1  -9876543210. DV1 2!  DV1 2@ D.", "-9876543210 ", "2VARIABLE")
        expect(ft, "11111111111. 2VALUE DVAL  DVAL D.", "11111111111 ", "2VALUE initial value")
        expect(ft, "22222222222. TO DVAL  DVAL D.", "22222222222 ", "TO modifies 2VALUE in interpret mode")
        expect(ft, ": SET-DVAL 33333333333. TO DVAL ; SET-DVAL DVAL D.", "33333333333 ", "TO modifies 2VALUE in compile mode")

        # 7. FLASH-SAVE + Hardware Reset of colon word with 2LITERAL & 2CONSTANT
        expect(ft, ": D-BIG 5000000000. D+ ;", "ok", "Define D-BIG with 2LITERAL")
        expect(ft, "1000000000. D-BIG D.", "6000000000 ", "D-BIG in RAM")
        expect(ft, "FLASH-SAVE", "Flash saved", "FLASH-SAVE relocates D-BIG", wait_sec=1.2)

        print(f"[INFO] Triggering real hardware reset on {args.board}...")
        ft.disconnect()
        hw_reset(args.board)
        time.sleep(0.5)
        ft.connect()

        expect(ft, "2000000000. D-BIG D. DEPTH .", "7000000000 0 ", "D-BIG survives hardware reset with DEPTH=0")
        expect(ft, "FLASH-RESET", "reset", "FLASH-RESET cleans up", wait_sec=0.8)

        print("\n=== ALL 100% DOUBLE & DOUBLE-EXT HARDWARE TESTS PASSED! ===")
    finally:
        ft.disconnect()


if __name__ == "__main__":
    main()
