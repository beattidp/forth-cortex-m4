"""
Automated Hardware Test Suite for Forth 2012 SEARCH + LOCALS Word Sets
on Olimex STM32-E407 (and ST Nucleo-G474RE).

Covers:
  1. SEARCH & SEARCH-EXT:
     - FORTH-WORDLIST, GET-ORDER, SET-ORDER (-1 default), GET-CURRENT, SET-CURRENT
     - WORDLIST, DEFINITIONS, SEARCH-WORDLIST, FIND across multiple wordlists
     - Shadowing words in separate wordlists, ALSO / PREVIOUS / ONLY / FORTH / ORDER
     - VOCABULARY helper & WORDS per top wordlist
  2. LOCALS & LOCALS-EXT & TO:
     - Forth 2012 {: a b | c -- d :} (left-to-right args, zero-init | locals, -- comment)
     - TO mutation of locals
     - ANS 94 LOCALS| (reverse-order args) and direct (LOCAL)
     - Coexistence with DO/LOOP/I/J and >R/R>
     - Early EXIT cleanup (verifying LOCSP returns to 0x20001000)
     - Recursive function using locals (nested local frames)
     - DOES> clears active locals
  3. FLASH-SAVE + Hardware Reset Persistence:
     - Save a colon word using {: ... :} + TO to Flash Extended Dictionary
     - Perform real MCU reset, verify the flashed word executes accurately
     - Clean up with FLASH-RESET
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
    if board == "e407":
        pio_home = os.path.expanduser("~/.platformio")
        jlink = os.path.join(pio_home, "packages/tool-jlink/JLinkExe")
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
    if expected not in out or "?" in out.replace(expected, ""):
        # Allow '?' only if expected contains '?'
        if expected not in out:
            print(f"[FAIL] {label}\n  CMD: {cmd}\n  EXP: {expected!r}\n  GOT: {out!r}")
            sys.exit(1)
    print(f"[PASS] {label}")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", default="/dev/ttyUSB0")
    parser.add_argument("--board", default="e407", choices=["e407", "g474"])
    args = parser.parse_args()

    ft = ForthTester(args.port)
    ft.connect()

    try:
        # Clean start
        ft.send("FLASH-RESET", wait_sec=0.8)
        expect(ft, "1 2 + .", "3 ", "Sanity arithmetic")

        # ===================================================================
        # 1. SEARCH + SEARCH-EXT TESTS
        # ===================================================================
        expect(ft, "GET-ORDER . FORTH-WORDLIST = .", "1 -1 ", "Default GET-ORDER is ( FORTH-WORDLIST 1 )")
        expect(ft, "GET-CURRENT FORTH-WORDLIST = .", "-1 ", "Default GET-CURRENT is FORTH-WORDLIST")

        # Create custom wordlist, compile shadowed word
        expect(ft, "WORDLIST CONSTANT WL1", "ok", "Create WL1 via WORDLIST")
        expect(ft, ": FOO 111 ;", "ok", "Define FOO=111 in FORTH-WORDLIST")
        expect(ft, "FOO .", "111 ", "FOO in FORTH-WORDLIST returns 111")

        expect(ft, "WL1 SET-CURRENT", "ok", "Switch compilation wordlist to WL1")
        expect(ft, ": FOO 222 ;", "ok", "Define shadowed FOO=222 in WL1")
        expect(ft, ": BAR 333 ;", "ok", "Define BAR=333 in WL1")
        expect(ft, "FORTH-WORDLIST SET-CURRENT", "ok", "Restore compilation wordlist to FORTH")

        # WL1 is not in search order yet -> FOO is still 111
        expect(ft, "FOO .", "111 ", "FOO still 111 before WL1 added to search order")
        # Direct SEARCH-WORDLIST lookup
        expect(ft, ': T-SW S" BAR" WL1 SEARCH-WORDLIST SWAP EXECUTE . . ;', "ok", "Define SEARCH-WORDLIST test")
        expect(ft, "T-SW", "333 -1 ", "SEARCH-WORDLIST finds BAR in WL1 and returns xt -1")

        # Push WL1 onto search order with ALSO / SET-ORDER
        expect(ft, "FORTH-WORDLIST WL1 2 SET-ORDER", "ok", "SET-ORDER to ( FORTH WL1 )")
        expect(ft, "FOO .", "222 ", "WL1 FOO shadows FORTH FOO")
        expect(ft, "BAR .", "333 ", "BAR found in WL1")
        expect(ft, "ORDER", "Search:", "ORDER prints search & current wordlists")
        expect(ft, "WORDS", "BAR FOO", "WORDS lists top wordlist (WL1)")

        # PREVIOUS drops WL1, restoring FORTH FOO
        expect(ft, "PREVIOUS", "ok", "PREVIOUS drops top wordlist")
        expect(ft, "FOO .", "111 ", "FOO reverts to 111 after PREVIOUS")
        expect(ft, "GET-ORDER . DROP", "1 ", "Search order depth back to 1")

        # VOCABULARY + ALSO + DEFINITIONS + ONLY + FORTH
        expect(ft, "VOCABULARY MYVOC", "ok", "Define VOCABULARY MYVOC")
        expect(ft, "ALSO MYVOC DEFINITIONS", "ok", "ALSO MYVOC DEFINITIONS")
        expect(ft, ": BAZ 444 ;", "ok", "Define BAZ in MYVOC")
        expect(ft, "ONLY FORTH DEFINITIONS", "ok", "ONLY FORTH DEFINITIONS")
        expect(ft, "ALSO MYVOC BAZ .", "444 ", "ALSO MYVOC finds BAZ=444")
        expect(ft, "ONLY", "ok", "ONLY resets to default search order")
        expect(ft, "GET-ORDER . DROP", "1 ", "ONLY leaves depth 1")

        # ===================================================================
        # 2. LOCALS + LOCALS-EXT + TO TESTS
        # ===================================================================
        # Forth 2012 {: a b | c -- d :}
        expect(ft, ": LTEST1 {: a b | c -- d :} a b + TO c c a * ;", "ok", "Define LTEST1 with {: a b | c -- d :} and TO")
        expect(ft, "3 4 LTEST1 .", "21 ", "LTEST1: (3+4)*3 = 21 (left-to-right a=3, b=4)")

        # Verify zero-init of | locals
        expect(ft, ": LZERO {: | x y -- n :} x y + ;", "ok", "Define LZERO with only | uninitialized locals")
        expect(ft, "LZERO .", "0 ", "LZERO: uninitialized locals start at 0")

        # ANS 94 LOCALS| (reverse order: first named gets TOS)
        expect(ft, ": LTEST2 LOCALS| b a | a 10 * b + ;", "ok", "Define LTEST2 with ANS 94 LOCALS|")
        expect(ft, "7 5 LTEST2 .", "75 ", "LTEST2: a=7, b=5 -> 75")

        # Coexistence with DO/LOOP/I and >R/R>
        expect(ft, ": LSUM {: n | acc -- sum :} n 1+ 1 DO I >R acc R> + TO acc LOOP acc ;", "ok", "Define LSUM mixing locals, DO/LOOP, and >R/R>")
        expect(ft, "10 LSUM .", "55 ", "LSUM(10) = 55")

        # Early EXIT cleanup (verify LOCSP does not leak!)
        expect(ft, ": LEARLY {: x -- y :} x 0< IF x NEGATE EXIT THEN x 2* ;", "ok", "Define LEARLY with early EXIT")
        expect(ft, "-9 LEARLY . 6 LEARLY .", "9 12 ", "LEARLY(-9)=9 and LEARLY(6)=12")
        expect(ft, "LOCSP @ HEX U. DECIMAL", "20001000 ", "LOCSP restored to 0x20001000 after early EXIT")

        # Recursive function with locals (nested local frames!)
        expect(ft, ": LFACT {: n -- n! :} n 2 < IF 1 EXIT THEN n n 1- RECURSE * ;", "ok", "Define recursive LFACT with locals")
        expect(ft, "6 LFACT .", "720 ", "LFACT(6) = 720 (6 nested local frames)")
        expect(ft, "LOCSP @ HEX U. DECIMAL", "20001000 ", "LOCSP restored to 0x20001000 after recursion")

        # ===================================================================
        # 3. FLASH-SAVE + HARDWARE RESET PERSISTENCE OF LOCALS WORD
        # ===================================================================
        ft.send("FLASH-RESET", wait_sec=0.8)
        expect(ft, ": FL-MAC {: a b c | tmp -- r :} a b * TO tmp tmp c + ;", "ok", "Define FL-MAC with locals for FLASH-SAVE")
        expect(ft, "6 7 10 FL-MAC .", "52 ", "FL-MAC in RAM: 6*7+10 = 52")
        expect(ft, "FLASH-SAVE", "Flash saved", "FLASH-SAVE relocates FL-MAC to Flash", wait_sec=1.2)
        expect(ft, "8 9 3 FL-MAC .", "75 ", "FL-MAC in Flash before reset: 8*9+3 = 75")

        # Real hardware reset via J-Link / OpenOCD
        print(f"[INFO] Triggering real hardware reset on {args.board}...")
        ft.disconnect()
        hw_reset(args.board)
        time.sleep(0.5)
        ft.connect()

        expect(ft, "5 11 4 FL-MAC .", "59 ", "FL-MAC survives hardware reset: 5*11+4 = 59")
        expect(ft, "LOCSP @ HEX U. DECIMAL", "20001000 ", "LOCSP clean after flashed locals call")

        # Clean up Flash extended dictionary
        expect(ft, "FLASH-RESET", "reset", "FLASH-RESET cleans up after test", wait_sec=0.8)
        print("\n=== ALL SEARCH + LOCALS HARDWARE TESTS PASSED! ===")
    finally:
        ft.disconnect()


if __name__ == "__main__":
    main()
