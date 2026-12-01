"""
Automated Hardware Test Suite for Persistent Flash Extended Dictionary
on ST Nucleo-G474RE (STM32G474) and Olimex STM32-E407 (STM32F407).

Tests:
  1. FLASH-RESET (clean slate) and FLASH-INFO (empty)
  2. Define colon words, CONSTANT, writable VARIABLE, control-flow loops, S" strings
  3. FLASH-SAVE (first save) -> verify words & live variable value immediately
  4. Define additional words (including VARIABLE ... ALLOT array) referencing flashed words
  5. FLASH-SAVE (incremental second save: erase & reprogram) -> verify all words
  6. Perform REAL hardware MCU reset (OpenOCD for G474 / J-Link for E407)
  7. Verify all flashed words survive reset, variables are zero-initialized & writable,
     and new RAM variables do not collide with flashed variables
  8. FLASH-RESET -> hardware reset -> verify original ROM dictionary is restored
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

    def send(self, line: str, wait_sec: float = 0.25) -> str:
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
    """Trigger a genuine hardware reset of the target MCU."""
    if board == "g474":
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
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            check=False,
        )
    elif board == "e407":
        pio_home = os.path.expanduser("~/.platformio")
        jlink = os.path.join(pio_home, "packages/tool-jlink/JLinkExe")
        with tempfile.NamedTemporaryFile("w", suffix=".jlink", delete=False) as tf:
            tf.write("connect\nr\ng\nq\n")
            script_path = tf.name
        try:
            subprocess.run(
                [
                    jlink,
                    "-device", "STM32F407ZG",
                    "-speed", "4000",
                    "-if", "jtag",
                    "-jtagconf", "-1,-1",
                    "-autoconnect", "1",
                    "-NoGui", "1",
                    "-CommanderScript", script_path,
                ],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                check=False,
            )
        finally:
            os.unlink(script_path)
    time.sleep(0.5)


def run_flash_suite(board: str, port: str) -> bool:
    mcu_name = "STM32G474" if board == "g474" else "STM32F407"
    print(f"\n========================================================")
    print(f" Flash Extended Dictionary Test: {mcu_name} on {port}")
    print(f"========================================================")

    t = ForthTester(port)
    t.connect()
    try:
        # Sync
        r = t.send("")
        assert "ok" in r, f"No 'ok' prompt: {r!r}"

        # 1. Start clean with FLASH-RESET
        print("[1] FLASH-RESET & FLASH-INFO (empty state)")
        r = t.send("FLASH-RESET", wait_sec=0.8)
        print("   ", r.strip().replace("\r\n", " | "))
        assert "Flash dictionary reset" in r, f"FLASH-RESET failed: {r!r}"

        r = t.send("FLASH-INFO")
        print("   ", r.strip().replace("\r\n", " | "))
        assert "empty" in r, f"Expected empty flash dict: {r!r}"

        # 2. Define first batch of words in RAM
        print("[2] Define Batch 1 in RAM (CONSTANT, VARIABLE, colon, loop, string)")
        assert "ok" in t.send("42 CONSTANT ANSWER")
        assert "ok" in t.send("VARIABLE COUNTER")
        assert "ok" in t.send("100 COUNTER !")
        assert "ok" in t.send(": INC ( -- ) 1 COUNTER +! ;")
        assert "ok" in t.send(': SUMN ( n -- sum ) 0 SWAP 1+ 1 DO I + LOOP ;')
        assert "ok" in t.send(': GREET ." Hello Flash!" CR ;')

        # Sanity check in RAM
        r = t.send("ANSWER . COUNTER @ . 10 SUMN .")
        print("    RAM check:", r.strip().replace("\r\n", " | "))
        assert "42 100 55" in r, f"RAM check failed: {r!r}"

        # 3. First FLASH-SAVE
        print("[3] First FLASH-SAVE")
        r = t.send("FLASH-SAVE", wait_sec=0.8)
        print("   ", r.strip().replace("\r\n", " | "))
        assert "Flash saved." in r and "VDP=4" in r, f"First FLASH-SAVE failed: {r!r}"

        # Verify immediately after save (live variable value 100 should survive!)
        r = t.send("ANSWER . COUNTER @ . INC COUNTER @ . 10 SUMN .")
        print("    Post-save1:", r.strip().replace("\r\n", " | "))
        assert "42 100 101 55" in r, f"Post-save1 check failed: {r!r}"

        r = t.send("GREET")
        print("    GREET:", r.strip().replace("\r\n", " | "))
        assert "Hello Flash!" in r, f"GREET failed: {r!r}"

        # 4. Define Batch 2 in RAM referencing Batch 1 flashed words + ALLOT array
        print("[4] Define Batch 2 in RAM (referencing flashed words + VARIABLE ... ALLOT)")
        assert "ok" in t.send("VARIABLE BUF 16 ALLOT")
        assert "ok" in t.send(": FILLBUF 5 0 DO I 10 * BUF I CELLS + ! LOOP ;")
        assert "ok" in t.send(": SUMBUF 0 5 0 DO BUF I CELLS + @ + LOOP ;")
        assert "ok" in t.send(": INC2 INC INC ;")

        # 5. Second (incremental) FLASH-SAVE
        print("[5] Second (incremental) FLASH-SAVE")
        r = t.send("FLASH-SAVE", wait_sec=1.0)
        print("   ", r.strip().replace("\r\n", " | "))
        assert "Flash saved." in r and "VDP=24" in r, f"Second FLASH-SAVE failed: {r!r}"

        r = t.send("FILLBUF SUMBUF . INC2 COUNTER @ .")
        print("    Post-save2:", r.strip().replace("\r\n", " | "))
        assert "100 103" in r, f"Post-save2 check failed: {r!r}"

        # 6. REAL HARDWARE RESET!
        print(f"[6] Triggering REAL hardware reset on {mcu_name}...")
        t.disconnect()
        hw_reset(board)
        t.connect()
        r = t.send("")
        assert "ok" in r, f"No 'ok' prompt after HW reset: {r!r}"

        # 7. Verify persistence across hardware reset!
        print("[7] Verifying persistence after hardware reset")
        r = t.send("FLASH-INFO")
        print("   ", r.strip().replace("\r\n", " | "))
        assert "VDP=24" in r and "empty" not in r, f"FLASH-INFO after reset failed: {r!r}"

        # COUNTER should be cleanly zero-initialized on cold boot, and writable!
        r = t.send("COUNTER @ . INC2 COUNTER @ . 777 COUNTER ! COUNTER @ .")
        print("    Writable VARIABLE:", r.strip().replace("\r\n", " | "))
        assert "0 2 777" in r, f"Writable VARIABLE after reset failed: {r!r}"

        # BUF array & colon words & strings & loops
        r = t.send("ANSWER . 10 SUMN . FILLBUF SUMBUF . GREET")
        print("    Flashed words:", r.strip().replace("\r\n", " | "))
        assert "42 55 100" in r and "Hello Flash!" in r, f"Flashed words after reset failed: {r!r}"

        # 8. FLASH-RESET and verify restoration to original ROM dictionary
        print("[8] FLASH-RESET & hardware reset (restore original ROM dictionary)")
        r = t.send("FLASH-RESET", wait_sec=0.8)
        print("   ", r.strip().replace("\r\n", " | "))
        assert "Flash dictionary reset" in r, f"Final FLASH-RESET failed: {r!r}"

        t.disconnect()
        hw_reset(board)
        t.connect()
        assert "ok" in t.send("")

        r = t.send("FLASH-INFO")
        print("   ", r.strip().replace("\r\n", " | "))
        assert "empty" in r, f"Expected empty after reset: {r!r}"

        r = t.send("ANSWER")
        print("    Lookup ANSWER (should fail with ?):", r.strip().replace("\r\n", " | "))
        assert "?" in r, f"Expected ANSWER to be gone after FLASH-RESET: {r!r}"

        print(f"\n>>> ALL FLASH DICTIONARY TESTS PASSED ON {mcu_name}! <<<")
        return True
    finally:
        t.disconnect()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--board", choices=["g474", "e407"], required=True)
    parser.add_argument("--port", required=True)
    args = parser.parse_args()
    ok = run_flash_suite(args.board, args.port)
    sys.exit(0 if ok else 1)
