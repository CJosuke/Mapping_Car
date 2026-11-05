#!/usr/bin/env python3
"""Simple USB serial command sender for the MAPril robot.

This script sends the same single-character commands used by the robot's Bluetooth
controller over a USB serial connection. It is intended for quick hardware testing
when the ESP32 is connected to a host machine over USB instead of Bluetooth.

Examples:
    python3 serial_usb_control.py --list
    python3 serial_usb_control.py --port /dev/cu.usbmodem1101 --command W
    python3 serial_usb_control.py --port /dev/cu.usbmodem1101 --interactive
"""

from __future__ import annotations

import argparse
import sys
import time

try:
    import serial
except ImportError:  # pragma: no cover - handled at runtime
    serial = None

COMMANDS = {
    "W": "forward",
    "S": "backward",
    "A": "turn left",
    "D": "turn right",
    "X": "stop",
    "1": "speed level 1",
    "2": "speed level 2",
    "3": "speed level 3",
    "J": "happy sound",
    "M": "mad sound",
    "T": "thinking sound",
    "C": "curious sound",
    "R": "toggle mapping session",
    "P": "dump map data",
    "H": "help",
    "?": "help",
}


def list_ports() -> list[str]:
    """Return available serial ports."""
    if serial is None:
        raise RuntimeError(
            "pyserial is not installed. Install it with: python3 -m pip install pyserial"
        )

    try:
        from serial.tools import list_ports
    except ImportError as exc:  # pragma: no cover
        raise RuntimeError("serial.tools.list_ports is unavailable") from exc

    ports = [port.device for port in list_ports.comports()]
    return sorted(set(ports))


def open_port(port: str, baud: int = 115200, timeout: float = 1.0):
    """Open a serial connection."""
    if serial is None:
        raise RuntimeError(
            "pyserial is not installed. Install it with: python3 -m pip install pyserial"
        )

    return serial.Serial(port, baudrate=baud, timeout=timeout)


def send_command(port: str, command: str, baud: int = 115200, timeout: float = 1.0) -> str:
    """Send a single command over USB serial and return any response."""
    command = command.strip()
    if not command:
        raise ValueError("No command provided.")

    with open_port(port, baud=baud, timeout=timeout) as serial_port:
        time.sleep(0.25)
        serial_port.write((command + "\n").encode("ascii"))
        time.sleep(0.1)

        response = b""
        while serial_port.in_waiting:
            response += serial_port.read(serial_port.in_waiting)
            time.sleep(0.05)

    text = response.decode("utf-8", errors="replace").strip()
    if text:
        return text
    return ""


def interactive_mode(port: str, baud: int = 115200) -> None:
    """Prompt the user for commands in a loop."""
    print(f"Connected to {port}. Type commands or 'exit' to quit.")
    print("Commands: " + ", ".join(f"{k} ({v})" for k, v in COMMANDS.items()))

    while True:
        try:
            user_input = input("MAPril> ").strip()
        except EOFError:
            print()
            break

        if not user_input:
            continue

        if user_input.lower() in {"exit", "quit"}:
            print("Disconnected.")
            break

        if user_input.lower() == "help":
            print("Commands: " + ", ".join(f"{k} ({v})" for k, v in COMMANDS.items()))
            continue

        if user_input.upper() not in COMMANDS and user_input.lower() not in {"forward", "backward", "left", "right", "stop", "happy", "mad", "thinking", "curious"}:
            print(f"Unknown command: {user_input}")
            continue

        command_key = user_input.upper()
        if user_input.lower() == "forward":
            command_key = "W"
        elif user_input.lower() == "backward":
            command_key = "S"
        elif user_input.lower() == "left":
            command_key = "A"
        elif user_input.lower() == "right":
            command_key = "D"
        elif user_input.lower() == "stop":
            command_key = "X"
        elif user_input.lower() == "happy":
            command_key = "J"
        elif user_input.lower() == "mad":
            command_key = "M"
        elif user_input.lower() == "thinking":
            command_key = "T"
        elif user_input.lower() == "curious":
            command_key = "C"

        try:
            response = send_command(port, command_key, baud=baud)
            if response:
                print(response)
        except Exception as exc:  # pragma: no cover - runtime failure path
            print(f"Command failed: {exc}")
            break


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description="Send commands to the MAPril robot over a USB serial port.")
    parser.add_argument("--port", help="Serial port, for example /dev/cu.usbmodem1101 or COM3")
    parser.add_argument("--command", help="Single command to send (W, S, A, D, X, 1, 2, 3, J, M, T, C, R, P, H, ?)")
    parser.add_argument("--interactive", action="store_true", help="Open interactive terminal mode")
    parser.add_argument("--list", action="store_true", help="List available serial ports")
    parser.add_argument("--baud", type=int, default=115200, help="Serial baud rate (default: 115200)")
    return parser


def main() -> int:
    parser = build_parser()
    args = parser.parse_args()

    if args.list:
        try:
            ports = list_ports()
        except RuntimeError as exc:
            print(exc, file=sys.stderr)
            return 1

        if not ports:
            print("No serial ports found.")
            return 0

        for port in ports:
            print(port)
        return 0

    if not args.port:
        parser.error("--port is required unless --list is used.")

    try:
        if args.command:
            response = send_command(args.port, args.command, baud=args.baud)
            if response:
                print(response)
            return 0

        if args.interactive:
            interactive_mode(args.port, baud=args.baud)
            return 0

        parser.error("Specify either --command or --interactive.")
    except Exception as exc:  # pragma: no cover - runtime failure path
        print(f"Error: {exc}", file=sys.stderr)
        return 1

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
