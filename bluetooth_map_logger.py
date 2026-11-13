#!/usr/bin/env python3

import argparse
import os
import select
import sys
import time
from datetime import datetime
from pathlib import Path

try:
    import serial
except ImportError as exc:
    raise SystemExit(
        "pyserial is required. Install it with: python3 -m pip install pyserial"
    ) from exc


DEFAULT_PORT = "/dev/cu.MAPril_Robot"
DEFAULT_BAUD = 115200


def parse_args():
    parser = argparse.ArgumentParser(
        description=(
            "Connect to the MAPril robot over Bluetooth serial, send motion commands, "
            "and automatically save map dumps when you press 'p'."
        )
    )
    parser.add_argument("--port", default=os.environ.get("MAPRIL_PORT", DEFAULT_PORT), help="Bluetooth serial port, e.g. /dev/cu.MAPril_Robot")
    parser.add_argument("--baud", type=int, default=DEFAULT_BAUD, help="Serial baud rate")
    parser.add_argument("--log-dir", default="bluetooth_logs", help="Directory where the logger writes the session and map files")
    return parser.parse_args()


def ensure_log_dir(path: str):
    log_dir = Path(path)
    log_dir.mkdir(parents=True, exist_ok=True)
    return log_dir


def timestamp_label():
    return datetime.now().strftime("%Y%m%d_%H%M%S")


def print_help():
    print("\nControls:")
    print("  w/a/s/d        = move forward/left/back/right")
    print("  x              = stop")
    print("  1/2/3          = speed levels")
    print("  0              = disconnect Bluetooth")
    print("  l/k            = start/stop lidar stepper")
    print("  v              = toggle live IMU/Lidar telemetry")
    print("  j/m/t/c/b/y/q  = quick sounds")
    print("  r              = start/stop mapping session")
    print("  p              = send MAP_DUMP over Bluetooth and save the returned CSV")
    print("  h/?            = help")
    print("  q              = quit")
    print("\nTip: keep the robot connected first with: blueutil --connect \"MAPril_Robot\"")


def main():
    args = parse_args()
    log_dir = ensure_log_dir(args.log_dir)
    session_file = log_dir / f"robot_bt_session_{timestamp_label()}.log"
    current_map_file = None
    in_map_payload = False

    print(f"Opening Bluetooth serial port: {args.port}")
    print(f"Baud: {args.baud}")
    print(f"Session log: {session_file}")
    print_help()

    try:
        ser = serial.Serial(args.port, args.baud, timeout=0.1)
    except serial.SerialException as exc:
        print(f"Could not open {args.port}")
        print(f"Reason: {exc}")
        print("Make sure the robot is paired and connected first:")
        print('  blueutil --connect "MAPril_Robot"')
        raise SystemExit(1)

    time.sleep(0.5)

    try:
        while True:
            # Read incoming bytes from the Bluetooth stream.
            if ser.in_waiting > 0:
                data = ser.read(ser.in_waiting)
                text = data.decode("utf-8", errors="replace")
                if text:
                    print(text, end="")
                    session_file.write_text(
                        session_file.read_text() + text if session_file.exists() else text,
                        encoding="utf-8",
                    )

                    if "MAP_BEGIN" in text:
                        in_map_payload = True
                        current_map_file = log_dir / f"map_dump_{timestamp_label()}.csv"
                        current_map_file.write_text("", encoding="utf-8")
                        current_map_file.write_text(text + "\n", encoding="utf-8")
                        print(f"\n[map capture started -> {current_map_file}]")

                    elif in_map_payload and current_map_file is not None:
                        with open(current_map_file, "a", encoding="utf-8") as map_fp:
                            map_fp.write(text)

                    if "MAP_END" in text:
                        in_map_payload = False
                        if current_map_file is not None:
                            print(f"\n[map capture saved -> {current_map_file}]")
                            current_map_file = None

            # Read keyboard input without blocking.
            ready, _, _ = select.select([sys.stdin], [], [], 0.05)
            if ready:
                key = sys.stdin.read(1)
                if not key:
                    continue

                cmd = key.lower()
                if cmd in {"w", "a", "s", "d", "x", "1", "2", "3", "0", "l", "k", "v", "j", "m", "t", "c", "b", "y", "q", "r", "h", "?", "p", "q"}:
                    if cmd == "q":
                        print("\nExiting logger.")
                        break

                    if cmd == "h":
                        print_help()

                    # Send the letter command as-is to the robot.
                    ser.write(cmd.encode("ascii"))
                    ser.write(b"\n")
                    print(f"[sent: {cmd}]")

                    if cmd == "p":
                        print("[waiting for MAP_BEGIN/MAP_END payload...]")

                elif key == "\x03":
                    print("\nExiting logger.")
                    break
                else:
                    print(f"[ignored: {key!r}]")

            time.sleep(0.02)

    finally:
        ser.close()
        print("\nBluetooth logger closed.")


if __name__ == "__main__":
    main()
