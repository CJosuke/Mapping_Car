#!/usr/bin/env python3
"""MAPril BLE logger: talks to the robot's BLE UART service, sends keyboard commands and saves map dumps."""

import argparse
import asyncio
import codecs
import os
import sys
import termios
import tty
from datetime import datetime
from pathlib import Path

try:
    from bleak import BleakClient, BleakScanner
except ImportError as exc:
    raise SystemExit(
        "bleak is required. Install it with: python3 -m pip install bleak"
    ) from exc


# Nordic UART Service layout, matching include/ble_serial_server.h on the robot.
SERVICE_UUID = "6e400001-b5a0-f393-e0a9-e50e24dcca9e"
RX_UUID = "6e400002-b5a0-f393-e0a9-e50e24dcca9e"  # we write commands here
TX_UUID = "6e400003-b5a0-f393-e0a9-e50e24dcca9e"  # robot notifies output here
DEFAULT_NAME = "MAPril_Robot"
PROJECT_ROOT = Path(__file__).resolve().parents[1]
DEFAULT_LOG_DIR = PROJECT_ROOT / "bluetooth_logs"
COMMAND_KEYS = {"w", "a", "s", "d", "x", "1", "2", "3", "0", "l", "k", "v", "g", "j", "m", "t", "c", "b", "y", "r", "h", "?", "p"}


def parse_args():
    parser = argparse.ArgumentParser(
        description=(
            "Connect to the MAPril robot over BLE, send motion commands, "
            "and automatically save map dumps when you press 'p'."
        )
    )
    parser.add_argument("--name", default=os.environ.get("MAPRIL_NAME", DEFAULT_NAME), help="BLE name of the robot")
    parser.add_argument("--address", default=os.environ.get("MAPRIL_ADDRESS"), help="Skip scanning and connect to this BLE address/UUID")
    parser.add_argument("--scan-timeout", type=float, default=10.0, help="Seconds to scan for the robot")
    parser.add_argument("--log-dir", type=Path, default=DEFAULT_LOG_DIR, help="Directory where the logger writes the session and map files")
    parser.add_argument("--data-prefix", default="MD", help="Prefix used for generated capture names (example: MD_11-15-26_001)")
    # Legacy flags from the Bluetooth Classic serial logger. Accepted and ignored so old commands still run.
    parser.add_argument("--port", help=argparse.SUPPRESS)
    parser.add_argument("--baud", help=argparse.SUPPRESS)
    return parser.parse_args()


def ensure_log_dir(path: str | Path):
    log_dir = Path(path)
    log_dir.mkdir(parents=True, exist_ok=True)
    return log_dir


def next_run_label(log_dir: Path, prefix: str = "mission") -> str:
    date_part = datetime.now().strftime("%m-%d-%y")
    index = 1
    while True:
        label = f"{prefix}_{date_part}_{index:03d}"
        if not (log_dir / label).exists():
            return label
        index += 1


def create_run_bundle(log_dir: Path, prefix: str = "MD") -> tuple[Path, Path, Path]:
    label = next_run_label(log_dir, prefix)
    run_dir = log_dir / label
    run_dir.mkdir(parents=True, exist_ok=False)
    session_file = run_dir / f"{label}_session.log"
    dump_file = run_dir / f"{label}_map.csv"
    return run_dir, session_file, dump_file


def timestamp_label():
    return datetime.now().strftime("%Y%m%d_%H%M%S")


def print_help():
    print("\nControls:")
    print("  w/a/s/d        = move forward/left/back/right")
    print("  x              = stop")
    print("  1/2/3          = speed levels")
    print("  0              = disconnect BLE")
    print("  l/k            = start/stop lidar stepper")
    print("  v              = toggle live IMU/Lidar telemetry")
    print("  g              = start/stop autonomous drive (default 5m target, dumps map on stop)")
    print("  j/m/t/c/b/y    = quick sounds")
    print("  r              = start/stop mapping session")
    print("  p              = send MAP_DUMP over BLE and save the returned CSV")
    print("  h/?            = help")
    print("  q              = quit")
    print("\nNo pairing needed: the logger scans for the BLE name 'MAPril_Robot' and connects.")


def enable_raw_keyboard():
    if not sys.stdin.isatty():
        return None
    fd = sys.stdin.fileno()
    old_settings = termios.tcgetattr(fd)
    tty.setcbreak(fd)
    return old_settings


def restore_keyboard(old_settings):
    if old_settings is not None:
        termios.tcsetattr(sys.stdin.fileno(), termios.TCSADRAIN, old_settings)


class MapCapture:
    """Line-based MAP_BEGIN..MAP_END capture that works however BLE splits the text into chunks."""

    def __init__(self, map_file: Path):
        self.map_file = map_file
        self.active = False
        self.carry = ""

    def feed(self, text: str) -> list[str]:
        messages: list[str] = []
        self.carry += text
        lines = self.carry.split("\n")
        self.carry = lines.pop()  # last element is a partial line (or empty)

        for line in lines:
            if not self.active and "MAP_BEGIN" in line:
                self.active = True
                self.map_file.write_text(line + "\n", encoding="utf-8")
                messages.append(f"[map capture started -> {self.map_file}]")
            elif self.active:
                with open(self.map_file, "a", encoding="utf-8") as map_fp:
                    map_fp.write(line + "\n")
                if "MAP_END" in line:
                    self.active = False
                    messages.append(f"[map capture saved -> {self.map_file}]")
        return messages


async def find_robot(args):
    if args.address:
        return args.address

    print(f"Scanning for BLE device '{args.name}' ...")

    def matches(device, advertisement):
        uuids = [u.lower() for u in (advertisement.service_uuids or [])]
        return device.name == args.name or advertisement.local_name == args.name or SERVICE_UUID in uuids

    return await BleakScanner.find_device_by_filter(matches, timeout=args.scan_timeout)


async def run(args):
    device = await find_robot(args)
    if device is None:
        print(f"Could not find '{args.name}'. Make sure the robot is powered on and not already connected to another device (such as the handheld controller).")
        print("On macOS, also allow Bluetooth for your terminal app in System Settings > Privacy & Security > Bluetooth.")
        return 1

    # Only create the run folder once the robot is found, so failed attempts leave nothing behind.
    log_dir = ensure_log_dir(args.log_dir)
    run_dir, session_file, dump_file = create_run_bundle(log_dir, args.data_prefix)
    print(f"Session log: {session_file}")

    loop = asyncio.get_running_loop()
    disconnected = asyncio.Event()
    keys: asyncio.Queue[str] = asyncio.Queue()
    decoder = codecs.getincrementaldecoder("utf-8")(errors="replace")
    capture = MapCapture(dump_file)

    def on_notify(_characteristic, data: bytearray):
        text = decoder.decode(bytes(data))
        if not text:
            return
        print(text, end="", flush=True)
        with open(session_file, "a", encoding="utf-8") as log_fp:
            log_fp.write(text)
        for message in capture.feed(text):
            print(f"\n{message}", flush=True)

    def on_disconnect(_client):
        loop.call_soon_threadsafe(disconnected.set)

    def on_stdin():
        for char in os.read(sys.stdin.fileno(), 32).decode("utf-8", errors="ignore"):
            keys.put_nowait(char)

    async with BleakClient(device, disconnected_callback=on_disconnect) as client:
        print(f"Connected to {getattr(device, 'name', None) or device}.")
        await client.start_notify(TX_UUID, on_notify)

        old_settings = enable_raw_keyboard()
        if sys.stdin.isatty():
            loop.add_reader(sys.stdin.fileno(), on_stdin)
        try:
            while not disconnected.is_set():
                try:
                    key = await asyncio.wait_for(keys.get(), timeout=0.2)
                except asyncio.TimeoutError:
                    continue

                cmd = key.lower()
                if cmd == "q" or key == "\x03":
                    print("\nExiting logger.")
                    break
                if cmd in COMMAND_KEYS:
                    if cmd == "h":
                        print_help()
                    await client.write_gatt_char(RX_UUID, cmd.encode("ascii") + b"\n", response=False)
                    print(f"[sent: {cmd}]")
                    if cmd == "p":
                        print("[waiting for MAP_BEGIN/MAP_END payload...]")
                    elif cmd == "g":
                        print("[autonomous drive toggled; the map is sent when it stops]")
                else:
                    print(f"[ignored: {key!r}]")

            if disconnected.is_set():
                print("\nRobot disconnected.")
        finally:
            if sys.stdin.isatty():
                loop.remove_reader(sys.stdin.fileno())
            restore_keyboard(old_settings)
    return 0


def main():
    args = parse_args()
    if args.port or args.baud:
        print("Note: --port and --baud are ignored; the logger now connects over BLE by name (--name).")

    print_help()

    try:
        code = asyncio.run(run(args))
    except KeyboardInterrupt:
        code = 0
    except Exception as exc:  # bleak raises platform-specific errors
        print(f"\nBLE error: {exc}")
        if "turned off" in str(exc).lower() or "not authorized" in str(exc).lower() or "permission" in str(exc).lower():
            print("Turn Bluetooth on, and allow your terminal app under System Settings > Privacy & Security > Bluetooth.")
        code = 1

    print("\nBLE logger closed.")
    raise SystemExit(code)


if __name__ == "__main__":
    main()
