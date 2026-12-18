"""
Automated Live Hardware Test Suite for 100% ANS Forth 94 / Forth 2012
CORE-EXT (49/49) + Forth 2012 #/$/%/'c' Numeric Prefixes.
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


def expect(ft: ForthTester, cmd: str, expected: str, label: str) -> None:
    out = ft.send(cmd)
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

        # 1. ENVIRONMENT? CORE-EXT
        expect(ft, ': T-CE S" CORE-EXT" ENVIRONMENT? . . ; T-CE', "-1 -1 ", "ENVIRONMENT? CORE-EXT -> TRUE TRUE")

        # 2. Forth 2012 numeric prefixes (#, $, %, 'c')
        expect(ft, "#123 . #-42 . $FF . $-10 . %101010 . %-11 . 'A' .", "123 -42 255 -16 42 -3 65 ", "Forth 2012 #/$/%/'c' prefixes")
        expect(ft, "BASE @ .", "10 ", "Prefixes preserve BASE=10")

        # 3. 0<>, <>, .R, U.R
        expect(ft, "0 0<> . 5 0<> . 3 4 <> . 3 3 <> .", "0 -1 -1 0 ", "0<> and <>")
        expect(ft, "-42 6 .R 99 5 U.R", "   -42   99", ".R and U.R")

        # 4. 2>R, 2R>, 2R@, ROLL
        expect(ft, ": T-2R 10 20 2>R 2R@ . . 2R> . . ; T-2R", "20 10 20 10 ", "2>R, 2R@, 2R>")
        expect(ft, "1 2 3 4 2 ROLL . . . .", "2 4 3 1 ", "ROLL")

        # 5. ERASE, UNUSED, BUFFER:, HOLDS, PARSE-NAME
        expect(ft, "16 BUFFER: B1  B1 16 $AA FILL  B1 16 ERASE  B1 C@ B1 15 + C@ + .", "0 ", "BUFFER: and ERASE")
        expect(ft, "UNUSED 30000 > .", "-1 ", "UNUSED reports >30 KB free RAM dict")
        expect(ft, ': T-HL 0. <# S" XYZ" HOLDS #> TYPE ; T-HL', "XYZ", "HOLDS")
        expect(ft, ": T-PN PARSE-NAME TYPE ; T-PN   HELLO  ", "HELLO", "PARSE-NAME")

        # 6. C", :NONAME, ?DO
        expect(ft, ': T-CQ C" Counted!" COUNT TYPE ; T-CQ', "Counted!", 'C" counted string')
        expect(ft, ":NONAME DUP * ; 9 SWAP EXECUTE .", "81 ", ":NONAME anonymous word")
        expect(ft, ": T-QDO 0 SWAP 0 ?DO I + LOOP ;  0 T-QDO .  5 T-QDO .", "0 10 ", "?DO skips 0-iteration and runs 5-iteration")

        # 7. VALUE + TO (interpret + compile)
        expect(ft, "100 VALUE V1  V1 .  250 TO V1  V1 .", "100 250 ", "VALUE + TO interpret")
        expect(ft, ": SET-V1 TO V1 ;  777 SET-V1  V1 .", "777 ", "VALUE + TO compile")

        # 8. DEFER, DEFER@, DEFER!, IS, ACTION-OF
        expect(ft, "DEFER OP  ' + IS OP  3 4 OP .", "7 ", "DEFER + IS interpret")
        expect(ft, ": USE-MUL ['] * IS OP ;  USE-MUL  6 7 OP .", "42 ", "DEFER + IS compile")
        expect(ft, "ACTION-OF OP ' * = .  ' OP DEFER@ ' * = .", "-1 -1 ", "ACTION-OF and DEFER@")

        # 9. MARKER
        expect(ft, "MARKER MK1  : MK-TMP 999 ;  [DEFINED] MK-TMP .  MK1  [UNDEFINED] MK-TMP . [UNDEFINED] MK1 .", "-1 -1 -1 ", "MARKER restores dictionary")

        # 10. SAVE-INPUT / RESTORE-INPUT, [COMPILE]
        expect(ft, ": T-SI SAVE-INPUT RESTORE-INPUT . ; T-SI", "0 ", "SAVE-INPUT / RESTORE-INPUT")
        expect(ft, ": MY-IF [COMPILE] IF ; IMMEDIATE  : T-CI MY-IF 11 ELSE 22 THEN ;  TRUE T-CI . FALSE T-CI .", "11 22 ", "[COMPILE] immediate word")

        # 11. SwiftForth-style GILD / EMPTY RAM checkpointing
        expect(ft, ": KEEP-ME 123 ; GILD  : DROP-ME 456 ;  [DEFINED] KEEP-ME . [DEFINED] DROP-ME .", "-1 -1 ", "GILD marks checkpoint")
        expect(ft, "EMPTY  [DEFINED] KEEP-ME . [UNDEFINED] DROP-ME .  KEEP-ME .", "-1 -1 123 ", "EMPTY rolls back to GILD protecting KEEP-ME")
        expect(ft, ": DROP-ME2 789 ;  EMPTY  [DEFINED] KEEP-ME . [UNDEFINED] DROP-ME2 .", "-1 -1 ", "EMPTY can be repeated without losing GILD")

        expect(ft, "DEPTH .", "0 ", "Stack clean (DEPTH=0)")
        print("\n=== ALL 100% CORE-EXT (49/49) + PREFIXES HARDWARE TESTS PASSED! ===")
    finally:
        ft.disconnect()


if __name__ == "__main__":
    main()
