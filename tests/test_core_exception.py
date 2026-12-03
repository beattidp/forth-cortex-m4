"""
Automated Hardware Test Suite for 100% ANS Forth 94 / Forth 2012 CORE
and EXCEPTION Word Sets on Olimex STM32-E407 (and ST Nucleo-G474RE).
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
    args = parser.parse_args()

    ft = ForthTester(args.port)
    ft.connect()

    try:
        # Clear stack
        ft.send("S0 SP!", wait_sec=0.2)

        # ===================================================================
        # 1. REMAINING CORE WORDS (100% CORE = 133/133)
        # ===================================================================
        # DEPTH
        expect(ft, "DEPTH .", "0 ", "DEPTH on empty stack is 0")
        expect(ft, "10 20 30 DEPTH . DROP DROP DROP DEPTH .", "3 0 ", "DEPTH tracks pushes and pops")

        # 2OVER
        expect(ft, "1 2 3 4 2OVER . . . . . .", "2 1 4 3 2 1 ", "2OVER duplicates second pair accurately")

        # MOVE (overlapping upward and downward)
        expect(ft, "CREATE MBUF 16 ALLOT", "ok", "Create MBUF for MOVE tests")
        expect(ft, ': MFILL S" ABCDEFGH" MBUF SWAP MOVE ; MFILL', "ok", "MOVE non-overlapping copy")
        expect(ft, "MBUF 8 TYPE", "ABCDEFGH", "MBUF contains ABCDEFGH")
        expect(ft, "MBUF DUP 2 + 6 MOVE MBUF 8 TYPE", "ABABCDEF", "MOVE overlapping upward (src < dst) preserves data")
        expect(ft, "MFILL MBUF 2 + MBUF 6 MOVE MBUF 8 TYPE", "CDEFGHGH", "MOVE overlapping downward (src > dst) preserves data")

        # ENVIRONMENT?
        expect(ft, ': T-ENV S" ADDRESS-UNIT-BITS" ENVIRONMENT? . . ; T-ENV', "-1 8 ", "ENVIRONMENT? ADDRESS-UNIT-BITS -> 8 TRUE")
        expect(ft, ': T-FLR S" FLOORED" ENVIRONMENT? . . ; T-FLR', "-1 0 ", "ENVIRONMENT? FLOORED -> FALSE TRUE")
        expect(ft, ': T-COR S" CORE" ENVIRONMENT? . . ; T-COR', "-1 -1 ", "ENVIRONMENT? CORE -> TRUE TRUE")
        expect(ft, ': T-EXC S" EXCEPTION" ENVIRONMENT? . . ; T-EXC', "-1 -1 ", "ENVIRONMENT? EXCEPTION -> TRUE TRUE")
        expect(ft, ': T-SRC S" SEARCH-ORDER" ENVIRONMENT? . . ; T-SRC', "-1 -1 ", "ENVIRONMENT? SEARCH-ORDER -> TRUE TRUE")
        expect(ft, ': T-LOC S" LOCALS" ENVIRONMENT? . . ; T-LOC', "-1 -1 ", "ENVIRONMENT? LOCALS -> TRUE TRUE")
        expect(ft, ': T-UNK S" NO-SUCH-QUERY" ENVIRONMENT? . ; T-UNK', "0 ", "ENVIRONMENT? unknown query -> FALSE")

        # ===================================================================
        # 2. EXCEPTION & EXCEPTION-EXT (CATCH, THROW, ABORT, ABORT")
        # ===================================================================
        # 0 THROW is a no-op
        expect(ft, "77 0 THROW .", "77 ", "0 THROW is a no-op")

        # Normal CATCH (no throw)
        expect(ft, ": E-OK 10 + ;", "ok", "Define E-OK")
        expect(ft, "5 ' E-OK CATCH . . DEPTH .", "0 15 0 ", "CATCH normal return yields ( result 0 )")

        # CATCH + THROW restores stack depth
        expect(ft, ": E-BOOM 111 222 42 THROW 333 ;", "ok", "Define E-BOOM")
        expect(ft, "99 ' E-BOOM CATCH . . DEPTH .", "42 99 0 ", "CATCH catches 42 THROW and restores stack depth")

        # Nested CATCH frames
        expect(ft, ": E-INNER 777 THROW ;", "ok", "Define E-INNER")
        expect(ft, ": E-OUTER ['] E-INNER CATCH DUP 777 = IF DROP 888 THROW THEN ;", "ok", "Define E-OUTER")
        expect(ft, "' E-OUTER CATCH . DEPTH .", "888 0 ", "Nested CATCH/THROW rethrows cleanly")

        # ABORT inside CATCH returns -1
        expect(ft, ": E-ABT ABORT ;", "ok", "Define E-ABT")
        expect(ft, "' E-ABT CATCH . DEPTH .", "-1 0 ", "ABORT inside CATCH returns -1")

        # ABORT" false vs true (caught and uncaught)
        expect(ft, ': E-ABQ ABORT" failed!" 55 ;', "ok", 'Define E-ABQ using ABORT"')
        expect(ft, "0 ' E-ABQ CATCH . . DEPTH .", "0 55 0 ", 'ABORT" with false flag continues normally')
        expect(ft, "-1 ' E-ABQ CATCH . DROP DEPTH .", "-2 0 ", 'ABORT" with true flag inside CATCH returns -2')
        expect(ft, "-1 E-ABQ", "failed!", 'Uncaught ABORT" prints message and aborts to REPL')
        expect(ft, "DEPTH .", "0 ", 'Stack is clean after uncaught ABORT"')

        # THROW out of nested LOCALS restores LOCSP cleanly!
        expect(ft, ": E-LOC-DEEP {: x y -- z :} x y + 99 THROW ;", "ok", "Define E-LOC-DEEP with locals + THROW")
        expect(ft, ": E-LOC-TOP {: a b -- c :} a b E-LOC-DEEP ;", "ok", "Define E-LOC-TOP calling E-LOC-DEEP")
        expect(ft, "10 20 ' E-LOC-TOP CATCH . DROP DROP DEPTH .", "99 0 ", "CATCH catches THROW across 2 nested local frames")
        expect(ft, "LOCSP @ HEX U. DECIMAL", "20001000 ", "LOCSP restored to 0x20001000 after THROW out of locals")

        # Uncaught THROW recovers cleanly
        expect(ft, "123 456 -99 THROW", "THROW -99", "Uncaught THROW prints code and recovers to REPL")
        expect(ft, "DEPTH .", "0 ", "Stack is clean after uncaught THROW")

        print("\n=== ALL 100% CORE + EXCEPTION HARDWARE TESTS PASSED! ===")
    finally:
        ft.disconnect()


if __name__ == "__main__":
    main()
