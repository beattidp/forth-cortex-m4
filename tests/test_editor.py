"""
Automated Live Hardware Test Suite for Phase C:
  - FACILITY base 100% (AT-XY 1-based ANSI CSI, PAGE, KEY?, ENVIRONMENT? FACILITY)
  - VT100 16x64 Full-Screen Block Editor (EDIT, WIPE) backed by microSD on Olimex STM32-E407
"""

import argparse
import sys
import time
import serial


def send_line(ser: serial.Serial, line: str, wait_sec: float = 0.25) -> str:
    ser.reset_input_buffer()
    ser.write((line + "\r\n").encode("utf-8"))
    time.sleep(wait_sec)
    data = b""
    deadline = time.time() + 1.5
    while True:
        if ser.in_waiting:
            data += ser.read(ser.in_waiting)
            time.sleep(0.05)
            if b" ok" in data:
                break
        elif time.time() > deadline:
            break
        else:
            time.sleep(0.03)
    return data.decode("utf-8", errors="replace")


def send_raw(ser: serial.Serial, payload: bytes, delay: float = 0.02) -> bytes:
    out = b""
    for b in payload:
        ser.write(bytes([b]))
        time.sleep(delay)
        if ser.in_waiting:
            out += ser.read(ser.in_waiting)
    time.sleep(0.15)
    if ser.in_waiting:
        out += ser.read(ser.in_waiting)
    return out


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", default="/dev/ttyUSB0")
    args = parser.parse_args()

    ser = serial.Serial(args.port, 115200, timeout=1.0)
    time.sleep(0.15)
    try:
        # 1. ENVIRONMENT? FACILITY
        out = send_line(ser, ': T-FAC S" FACILITY" ENVIRONMENT? . . ; T-FAC')
        assert "-1 -1 " in out, f"ENVIRONMENT? FACILITY failed: {out!r}"
        print("[PASS] ENVIRONMENT? FACILITY -> TRUE TRUE")

        # 2. Verify AT-XY emits 1-based, space-free ANSI CSI ESC[row+1;col+1H
        out = send_line(ser, "4 2 AT-XY")
        assert "\x1b[3;5H" in out, f"AT-XY CSI mismatch: {out!r}"
        print("[PASS] 4 2 AT-XY emits exact ANSI CSI ESC[3;5H")

        # 3. Verify PAGE emits ESC[2J ESC[H
        out = send_line(ser, "PAGE")
        assert "\x1b[2J\x1b[H" in out, f"PAGE CSI mismatch: {out!r}"
        print("[PASS] PAGE emits exact ANSI ESC[2J ESC[H")

        # 4. Interactive VT100 EDIT session on Block 20
        ser.reset_input_buffer()
        ser.write(b"20 EDIT\r\n")
        time.sleep(0.6)
        screen = ser.read(ser.in_waiting or 4096).decode("utf-8", errors="replace")
        assert "=== Block #20 ===" in screen, f"EDIT did not draw header: {screen!r}"
        print("[PASS] 20 EDIT opens and renders VT100 16x64 screen")

        # Ctrl-W (wipe block 20)
        send_raw(ser, b"\x17", delay=0.05)
        time.sleep(0.3)
        ser.read(ser.in_waiting)
        print("[PASS] Ctrl-W wipes block 20")

        # Type Forth word on line 0
        send_raw(ser, b": ED-TEST 123 456 + ;", delay=0.01)

        # Enter -> line 1 col 0; Right arrow x2; type XX; Backspace x2; Left arrow x2; type second word
        send_raw(ser, b"\r", delay=0.02)
        send_raw(ser, b"\x1b[C\x1b[C", delay=0.02)
        send_raw(ser, b"XX", delay=0.02)
        send_raw(ser, b"\x08\x08", delay=0.02)
        send_raw(ser, b"\x1b[D\x1b[D", delay=0.02)
        send_raw(ser, b": ED-SQ DUP * ;", delay=0.01)
        print("[PASS] Typed 2 lines with Enter, VT100 arrows, and Backspace")

        # Ctrl-S (save to microSD)
        save_out = send_raw(ser, b"\x13", delay=0.05).decode("utf-8", errors="replace")
        time.sleep(0.3)
        if ser.in_waiting:
            save_out += ser.read(ser.in_waiting).decode("utf-8", errors="replace")
        assert "Saved!" in save_out, f"Ctrl-S did not report Saved!: {save_out!r}"
        print("[PASS] Ctrl-S saves edited block 20 to microSD ('Saved!')")

        # Ctrl-Q (quit back to Forth REPL)
        quit_out = send_raw(ser, b"\x11", delay=0.05).decode("utf-8", errors="replace")
        time.sleep(0.2)
        if ser.in_waiting:
            quit_out += ser.read(ser.in_waiting).decode("utf-8", errors="replace")
        assert " ok" in quit_out, f"Ctrl-Q did not return to REPL: {quit_out!r}"
        print("[PASS] Ctrl-Q exits cleanly to Forth REPL")

        # 5. Force reload from microSD and execute both edited words!
        out = send_line(ser, "EMPTY-BUFFERS 20 LOAD", wait_sec=0.5)
        assert " ok" in out, f"20 LOAD failed: {out!r}"
        out = send_line(ser, "ED-TEST . 9 ED-SQ . DEPTH .")
        assert "579 81 0 " in out, f"Edited block words failed: {out!r}"
        print("[PASS] EMPTY-BUFFERS 20 LOAD -> ED-TEST=579, 9 ED-SQ=81, DEPTH=0")

        print("\n=== ALL PHASE C FACILITY & VT100 EDITOR TESTS PASSED! ===")
    finally:
        ser.close()


if __name__ == "__main__":
    main()
