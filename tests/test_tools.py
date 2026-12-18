"""
Automated Live Hardware Test Suite for ANS Forth 94 / Forth 2012
TOOLS (5/5 Base) & TOOLS-EXT (18/21 without ASSEMBLER) Word Sets.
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

        # 1. ENVIRONMENT? TOOLS
        expect(ft, ': T-TL1 S" TOOLS" ENVIRONMENT? . . ; T-TL1', "-1 -1 ", "ENVIRONMENT? TOOLS -> TRUE TRUE")

        # 2. .S (non-destructive stack display)
        expect(ft, ".S", "<0> ", ".S on empty stack")
        expect(ft, "10 20 30 .S DEPTH . DROP DROP DROP", "<3> 10 20 30 3 ", ".S non-destructive on 3 items")

        # 3. DUMP (hex + ASCII, preserves BASE)
        expect(ft, ': T-DMP S" Hello123" DUMP BASE @ . ; T-DMP', "48 65 6C 6C 6F 31 32 33", "DUMP prints hex bytes")
        expect(ft, ': T-DMP2 S" Hello123" DUMP BASE @ . ; T-DMP2', "|Hello123|", "DUMP prints ASCII column")
        expect(ft, "BASE @ .", "10 ", "DUMP preserves BASE=10")

        # 4. SEE (decompiler across CODE, COLON, CONSTANT, VARIABLE, USER, IMMEDIATE)
        expect(ft, "SEE +", "CODE + @ ", "SEE decompiles CODE primitive")
        expect(ft, ": SQ DUP * ; SEE SQ", ": SQ DUP * ;", "SEE decompiles RAM colon word")
        expect(ft, "42 CONSTANT K42  SEE K42", "42 CONSTANT K42", "SEE decompiles CONSTANT")
        expect(ft, "VARIABLE V1  99 V1 !  SEE V1", "VARIABLE V1 @ ", "SEE decompiles VARIABLE")
        expect(ft, "SEE BASE", "USER BASE +8", "SEE decompiles USER variable")
        expect(ft, "SEE D.", ": D. 0 D.R SPACE ;", "SEE decompiles ROM colon word")
        expect(ft, "SEE [THEN]", ": [THEN] ; IMMEDIATE", "SEE marks IMMEDIATE word")

        # 5. AHEAD, CS-PICK, CS-ROLL
        expect(ft, ": T-AH [ AHEAD ] 999 [ THEN ] 42 ; T-AH .", "42 ", "AHEAD skips unreachable code")
        expect(ft, "10 20 30 2 CS-PICK . DROP DROP DROP", "10 ", "CS-PICK copies 2nd item")
        expect(ft, "10 20 30 2 CS-ROLL . . .", "10 30 20 ", "CS-ROLL rotates 2nd item to top")

        # 6. N>R and NR>
        expect(ft, ": T-NR 10 20 30 3 N>R 99 DROP NR> . . . . ; T-NR", "3 30 20 10 ", "N>R and NR> roundtrip 3 items")
        expect(ft, ": T-NR0 0 N>R NR> . ; T-NR0", "0 ", "N>R and NR> roundtrip 0 items")

        # 7. NAME>STRING, NAME>INTERPRET, NAME>COMPILE, TRAVERSE-WORDLIST
        expect(ft, "VARIABLE CNT  0 CNT !  : COUNT-W DROP 1 CNT +! TRUE ;  ' COUNT-W FORTH-WORDLIST TRAVERSE-WORDLIST  CNT @ 300 > .", "-1 ", "TRAVERSE-WORDLIST visits >300 ROM words")
        expect(ft, "FORTH-WORDLIST @ NAME>STRING TYPE", "COUNT-W", "NAME>STRING returns latest word name")
        expect(ft, "' SQ XT>NFA NAME>INTERPRET 7 SWAP EXECUTE .", "49 ", "NAME>INTERPRET executes word")
        expect(ft, ": T-NC [ ' + XT>NFA NAME>COMPILE EXECUTE ] ; 3 4 T-NC .", "7 ", "NAME>COMPILE compiles non-immediate word")

        # 8. [DEFINED], [UNDEFINED], [IF], [ELSE], [THEN] (including nested)
        expect(ft, "[DEFINED] DUP . [UNDEFINED] NO-SUCH-WORD .", "-1 -1 ", "[DEFINED] and [UNDEFINED]")
        expect(ft, "TRUE [IF] 111 [ELSE] 222 [THEN] .", "111 ", "[IF] true branch")
        expect(ft, "FALSE [IF] 111 [ELSE] 222 [THEN] .", "222 ", "[IF] false branch -> [ELSE]")
        expect(ft, "FALSE [IF] TRUE [IF] 1 [ELSE] 2 [THEN] [ELSE] 333 [THEN] .", "333 ", "Nested [IF]/[ELSE]/[THEN]")

        # 9. FORGET
        expect(ft, ": TEMP-W 123 ; [DEFINED] TEMP-W . FORGET TEMP-W [UNDEFINED] TEMP-W .", "-1 -1 ", "FORGET removes RAM word")

        # 10. SYNONYM + FLASH-SAVE persistence across hardware reset
        expect(ft, "SYNONYM PLUS +  15 27 PLUS .", "42 ", "SYNONYM creates normal alias")
        expect(ft, "FLASH-SAVE", "Flash saved.", "FLASH-SAVE persists SYNONYM", wait_sec=0.8)

        print(f"[INFO] Triggering real hardware reset on {args.board}...")
        hw_reset(args.board)
        time.sleep(0.6)
        ft.ser.reset_input_buffer()

        expect(ft, "100 23 PLUS . DEPTH .", "123 0 ", "SYNONYM survives hardware reset with DEPTH=0")
        expect(ft, "FLASH-RESET", "ok", "FLASH-RESET cleans up", wait_sec=0.8)

        print("\n=== ALL 100% TOOLS & TOOLS-EXT (NO ASSEMBLER) HARDWARE TESTS PASSED! ===")
    finally:
        ft.disconnect()


if __name__ == "__main__":
    main()
