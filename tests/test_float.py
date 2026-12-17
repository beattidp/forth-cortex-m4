"""
Automated Hardware Test Suite for Hardware FPv4-SP FLOAT (31/31) & Core FLOAT-EXT (17)
on ST Nucleo-G474RE, Olimex STM32-E407, and Olimex STM32-P407.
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
    elif board == "g474":
        pio_home = os.path.expanduser("~/.platformio")
        openocd = os.path.join(pio_home, "packages/tool-openocd/bin/openocd")
        scripts = os.path.join(pio_home, "packages/tool-openocd/openocd/scripts")
        subprocess.run(
            [
                openocd, "-s", scripts,
                "-f", "board/st_nucleo_g4.cfg",
                "-c", "reset_config srst_only connect_assert_srst",
                "-c", "init; reset run; shutdown",
            ],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
        )


def expect(ft: ForthTester, cmd: str, expected: str, label: str, wait_sec: float = 0.2) -> None:
    out = ft.send(cmd, wait_sec=wait_sec)
    if expected not in out:
        print(f"[FAIL] {label}\n  CMD: {cmd}\n  EXP: {expected!r}\n  GOT: {out!r}")
        sys.exit(1)
    print(f"[PASS] {label}")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", default="/dev/ttyUSB2")
    parser.add_argument("--board", default="p407", choices=["p407", "e407", "g474"])
    parser.add_argument("--skip-reset", action="store_true")
    args = parser.parse_args()

    ft = ForthTester(args.port)
    ft.connect()

    try:
        ft.send("ABORT", wait_sec=0.2)
        ft.send("FLASH-RESET", wait_sec=0.8)

        # 1. ENVIRONMENT? & FDEPTH
        expect(ft, ': T-F1 S" FLOATING" ENVIRONMENT? . . ; T-F1', "-1 -1 ", "ENVIRONMENT? FLOATING -> TRUE TRUE")
        expect(ft, ': T-F2 S" FLOATING-STACK" ENVIRONMENT? . . ; T-F2', "-1 256 ", "ENVIRONMENT? FLOATING-STACK -> 256 TRUE")
        expect(ft, "FDEPTH .", "0 ", "FDEPTH starts at 0")

        # 2. Stack ops & hardware VFP arithmetic
        expect(ft, "3.0E0 4.0E0 F+ F>S .", "7 ", "3.0E0 + 4.0E0 = 7")
        expect(ft, "10.5E0 2.5E0 F- F>S .", "8 ", "10.5E0 - 2.5E0 = 8")
        expect(ft, "6.0E0 7.0E0 F* F>S .", "42 ", "6.0E0 * 7.0E0 = 42")
        expect(ft, "84.0E0 2.0E0 F/ F>S .", "42 ", "84.0E0 / 2.0E0 = 42")
        expect(ft, "25.0E0 FSQRT F>S .", "5 ", "FSQRT(25.0) = 5")
        expect(ft, "-9.5E0 FABS FNEGATE F>S .", "-9 ", "FABS and FNEGATE")
        expect(ft, "3.0E0 7.0E0 FMIN F>S . 3.0E0 7.0E0 FMAX F>S .", "3 7 ", "FMIN and FMAX")
        expect(ft, "1.0E0 2.0E0 3.0E0 FROT F>S . F>S . F>S .", "1 3 2 ", "FROT reorders (1 2 3 -> 2 3 1)")
        expect(ft, "10.0E0 20.0E0 FOVER F>S . FSWAP F>S . 99.0E0 FDROP F>S .", "10 10 20 ", "FOVER, FSWAP, FDROP")
        expect(ft, "5.0E0 FDUP F* F>S .", "25 ", "FDUP")

        # 3. Rounding & comparisons
        expect(ft, "-1.5E0 FLOOR F>S . 1.5E0 FLOOR F>S .", "-2 1 ", "FLOOR(-1.5)=-2, FLOOR(1.5)=1")
        expect(ft, "2.6E0 FROUND F>S . -2.6E0 FROUND F>S .", "3 -3 ", "FROUND(2.6)=3, FROUND(-2.6)=-3")
        expect(ft, "-2.9E0 FTRUNC F>S .", "-2 ", "FTRUNC(-2.9)=-2")
        expect(ft, "0.0E0 F0= . 1.0E0 F0= . -1.0E0 F0< . 1.0E0 F0< .", "-1 0 -1 0 ", "F0= and F0<")
        expect(ft, "1.5E0 2.5E0 F< . 2.5E0 1.5E0 F< .", "-1 0 ", "F<")
        expect(ft, "1.0E0 1.0001E0 0.001E0 F~ . 1.0E0 1.01E0 0.001E0 F~ .", "-1 0 ", "F~ absolute tolerance")
        expect(ft, "3.14E0 3.14E0 0.0E0 F~ .", "-1 ", "F~ exact bitwise equality")

        # 4. Integer <-> Float conversions
        expect(ft, "-42 S>F F>S .", "-42 ", "S>F / F>S roundtrip")
        expect(ft, "100000 S>D D>F F>D DROP .", "100000 ", "D>F / F>D roundtrip")

        # 5. Memory & defining words
        expect(ft, "FVARIABLE FV1  3.5E0 FV1 F!  FV1 F@ 2.0E0 F* F>S .", "7 ", "FVARIABLE, F!, F@")
        expect(ft, "3.14159E0 FCONSTANT PI  PI 100.0E0 F* F>S .", "314 ", "FCONSTANT")
        expect(ft, "1 FLOATS . 100 FLOAT+ .", "4 104 ", "FLOATS and FLOAT+")

        # 6. >FLOAT, REPRESENT, F., FS., FE., PRECISION
        expect(ft, ': T-PF S" -12.34E1" >FLOAT . F>S . ; T-PF', "-1 -123 ", ">FLOAT parses -12.34E1")
        expect(ft, ': T-BL S"    " >FLOAT . F0= . ; T-BL', "-1 -1 ", ">FLOAT blank string -> 0.0E TRUE")
        expect(ft, "PRECISION . 5 SET-PRECISION PRECISION . 7 SET-PRECISION", "7 5 ", "PRECISION / SET-PRECISION")
        expect(ft, "3.14159E0 F.", "3.14159", "F. prints fixed-point 3.14159")
        expect(ft, "1234.5E0 FS.", "1.234500E3 ", "FS. prints scientific notation")
        expect(ft, "12345.0E0 FE.", "12.34500E3 ", "FE. prints engineering notation")

        # 7. CATCH/THROW unwinds FSP cleanly
        expect(ft, ": F-BOOM 1.0E0 2.0E0 3.0E0 77 THROW ;", "ok", "Define F-BOOM")
        expect(ft, "' F-BOOM CATCH . FDEPTH .", "77 0 ", "CATCH/THROW unwinds FP stack (FDEPTH=0)")

        # 8. FLASH-SAVE + Hardware Reset of colon word with FLITERALs
        expect(ft, ": C>F 1.8E0 F* 32.0E0 F+ ;", "ok", "Define C>F using FLITERALs")
        expect(ft, "100.0E0 C>F F>S .", "212 ", "C>F(100) = 212 in RAM")
        expect(ft, "FLASH-SAVE", "Flash saved", "FLASH-SAVE relocates C>F with (FLIT) cells", wait_sec=1.2)
        expect(ft, "0.0E0 C>F F>S .", "32 ", "C>F(0) = 32 in Flash before reset")

        if not args.skip_reset:
            print(f"[INFO] Triggering real hardware reset on {args.board}...")
            ft.disconnect()
            hw_reset(args.board)
            time.sleep(0.5)
            ft.connect()
            expect(ft, "100.0E0 C>F F>S . FDEPTH . DEPTH .", "212 0 0 ", "C>F(100)=212 survives hardware reset")
            expect(ft, "FLASH-RESET", "reset", "FLASH-RESET cleans up", wait_sec=0.8)

        print("\n=== ALL HARDWARE FPv4-SP FLOAT TESTS PASSED! ===")
    finally:
        ft.disconnect()


if __name__ == "__main__":
    main()
