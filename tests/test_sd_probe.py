"""
Read-Only Hardware Verification Suite for Olimex STM32-E407 SDIO microSD Driver
and Partition/Format Inspector (Phase A: SD-INIT, SD-INFO, SD-READ, SD-PROBE).
"""

import argparse
import sys
import time
import serial


def send(ser: serial.Serial, cmd: str, wait_sec: float = 0.6) -> str:
    ser.reset_input_buffer()
    ser.write((cmd + "\r\n").encode("utf-8"))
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


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", default="/dev/ttyUSB0")
    args = parser.parse_args()

    ser = serial.Serial(args.port, 115200, timeout=1.0)
    time.sleep(0.2)
    try:
        out = send(ser, "SD-INIT .", wait_sec=0.8)
        assert "0 " in out, f"SD-INIT failed: {out!r}"
        print("[PASS] SD-INIT returned 0")

        out = send(ser, "SD-INFO", wait_sec=0.5)
        assert "SD: " in out and "sectors" in out, f"SD-INFO failed: {out!r}"
        print(f"[PASS] SD-INFO: {out.splitlines()[1] if len(out.splitlines()) > 1 else out!r}")

        out = send(ser, "SD-PROBE", wait_sec=0.8)
        assert "LBA0:" in out, f"SD-PROBE failed: {out!r}"
        print("[PASS] SD-PROBE output:")
        for line in out.splitlines():
            if line.strip() and line.strip() not in ("SD-PROBE", "ok"):
                print(f"       {line}")

        out = send(ser, "HEX 20016000 0 SD-READ . DECIMAL", wait_sec=0.5)
        assert "0 " in out, f"SD-READ LBA 0 failed: {out!r}"
        print("[PASS] SD-READ LBA 0 returned 0")

        out = send(ser, "DEPTH .", wait_sec=0.3)
        assert "0 " in out, f"Stack leak detected: {out!r}"
        print("[PASS] DEPTH == 0 (clean stack)")

        print("\n=== ALL PHASE A SDIO READ-ONLY TESTS PASSED! ===")
    finally:
        ser.close()


if __name__ == "__main__":
    main()
