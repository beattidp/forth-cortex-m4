"""
Automated Live Hardware Test Suite for ANS Forth 94 / Forth 2012
STRING (8/8 Base) & STRING-EXT (3/3 Ext) Word Sets.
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

        # 1. ENVIRONMENT? STRING & STRING-EXT
        expect(ft, ': T-S1 S" STRING" ENVIRONMENT? . . ; T-S1', "-1 -1 ", "ENVIRONMENT? STRING -> TRUE TRUE")
        expect(ft, ': T-S2 S" STRING-EXT" ENVIRONMENT? . . ; T-S2', "-1 -1 ", "ENVIRONMENT? STRING-EXT -> TRUE TRUE")

        # 2. -TRAILING
        expect(ft, ': T-TR S" abc   " -TRAILING . NIP ; T-TR', "3 ", "-TRAILING strips trailing spaces")
        expect(ft, ': T-TR2 S"    " -TRAILING . NIP ; T-TR2', "0 ", "-TRAILING all spaces -> 0")
        expect(ft, ': T-TR3 S" xyz" -TRAILING . NIP ; T-TR3', "3 ", "-TRAILING no spaces -> unchanged")

        # 3. /STRING, BLANK, CMOVE, CMOVE>
        expect(ft, ': T-SL S" HELLO" 2 /STRING TYPE ; T-SL', "LLO", "/STRING trims prefix")
        expect(ft, "CREATE SBUF 16 ALLOT  SBUF 8 BLANK  SBUF 8 -TRAILING NIP .", "0 ", "BLANK fills with spaces")
        expect(ft, ': T-CM S" ABCDEF" SBUF SWAP CMOVE SBUF 6 TYPE ; T-CM', "ABCDEF", "CMOVE copies string")
        expect(ft, "SBUF SBUF 2 + 4 CMOVE> SBUF 6 TYPE", "ABABCD", "CMOVE> overlapping upward copy")

        # 4. COMPARE
        expect(ft, ': T-CMP1 S" abc" S" abc" COMPARE . ; T-CMP1', "0 ", "COMPARE equal -> 0")
        expect(ft, ': T-CMP2 S" abc" S" abd" COMPARE . ; T-CMP2', "-1 ", "COMPARE less -> -1")
        expect(ft, ': T-CMP3 S" abd" S" abc" COMPARE . ; T-CMP3', "1 ", "COMPARE greater -> 1")
        expect(ft, ': T-CMP4 S" ab" S" abc" COMPARE . ; T-CMP4', "-1 ", "COMPARE shorter prefix -> -1")
        expect(ft, ': T-CMP5 S" abc" S" ab" COMPARE . ; T-CMP5', "1 ", "COMPARE longer prefix -> 1")

        # 5. SEARCH
        expect(ft, ': T-SR1 S" hello world" S" world" SEARCH . TYPE ; T-SR1', "-1 world", "SEARCH finds substring")
        expect(ft, ': T-SR2 S" hello world" S" xyz" SEARCH . TYPE ; T-SR2', "0 hello world", "SEARCH miss returns original")
        expect(ft, ': T-SR3 S" hello" PAD 0 SEARCH . TYPE ; T-SR3', "-1 hello", "SEARCH empty needle matches")
        expect(ft, ': T-SR4 S" hi" S" hello" SEARCH . TYPE ; T-SR4', "0 hi", "SEARCH needle longer than haystack")

        # 6. UNESCAPE (STRING-EXT)
        expect(ft, 'CREATE UBUF 32 ALLOT : T-UN S" a%b%c" UBUF UNESCAPE TYPE ; T-UN', "a%%b%%c", "UNESCAPE doubles %")
        expect(ft, ': T-UN2 S" plain" UBUF UNESCAPE TYPE ; T-UN2', "plain", "UNESCAPE plain string")

        # 7. REPLACES & SUBSTITUTE (STRING-EXT)
        expect(ft, 'CREATE OBUF 64 ALLOT', "ok", "Create OBUF")
        expect(ft, ': T-REP1 S" Forth" S" lang" REPLACES S" Cortex-M4" S" cpu" REPLACES ; T-REP1', "ok", "REPLACES registers macros")
        expect(ft, ': T-SUB1 S" Hello %lang% on %cpu%!" OBUF 64 SUBSTITUTE . TYPE ; T-SUB1', "2 Hello Forth on Cortex-M4!", "SUBSTITUTE expands 2 macros")
        expect(ft, ': T-SUB2 S" 100%% %lang% %unknown% %unterm" OBUF 64 SUBSTITUTE . TYPE ; T-SUB2', "1 100% Forth %unknown% %unterm", "SUBSTITUTE handles %%, unknown, and unterminated %")
        expect(ft, ': T-REP2 S" ANS-Forth" S" lang" REPLACES ; T-REP2', "ok", "REPLACES updates existing macro")
        expect(ft, ': T-SUB3 S" %lang%" OBUF 64 SUBSTITUTE . TYPE ; T-SUB3', "1 ANS-Forth", "SUBSTITUTE uses updated macro")
        expect(ft, ': T-SUB4 S" %lang%" OBUF 4 SUBSTITUTE . 2DROP ; T-SUB4', "-1 ", "SUBSTITUTE overflow returns n < 0")

        # 8. SLITERAL + FLASH-SAVE persistence across hardware reset
        expect(ft, ': MAKE-SL S" PERSIST-SLIT" ; : GET-SL [ MAKE-SL ] SLITERAL ;', "ok", "Define GET-SL with SLITERAL")
        expect(ft, "GET-SL TYPE", "PERSIST-SLIT", "SLITERAL works in RAM")
        expect(ft, "FLASH-SAVE", "Flash saved.", "FLASH-SAVE relocates SLITERAL word", wait_sec=0.8)

        print(f"[INFO] Triggering real hardware reset on {args.board}...")
        hw_reset(args.board)
        time.sleep(0.6)
        ft.ser.reset_input_buffer()

        expect(ft, "GET-SL TYPE DEPTH .", "PERSIST-SLIT0 ", "SLITERAL survives hardware reset with DEPTH=0")
        expect(ft, "FLASH-RESET", "ok", "FLASH-RESET cleans up", wait_sec=0.8)

        print("\n=== ALL 100% STRING & STRING-EXT HARDWARE TESTS PASSED! ===")
    finally:
        ft.disconnect()


if __name__ == "__main__":
    main()
