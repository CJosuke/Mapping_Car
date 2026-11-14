#!/usr/bin/env python3

import argparse
import sys
from pathlib import Path

from bluetooth_map_logger import DEFAULT_BAUD, DEFAULT_LOG_DIR, DEFAULT_PORT, main as run_logger


def parse_args():
    parser = argparse.ArgumentParser(
        description="Capture a MAPril autonomous-drive session and save the session log plus map CSV using a dated, indexed naming convention."
    )
    parser.add_argument("--port", default=DEFAULT_PORT, help="Bluetooth serial port, e.g. /dev/cu.MAPril_Robot")
    parser.add_argument("--baud", type=int, default=DEFAULT_BAUD, help="Serial baud rate")
    parser.add_argument("--log-dir", type=Path, default=DEFAULT_LOG_DIR, help="Directory where the logger stores captured mission data")
    parser.add_argument("--data-prefix", default="autodrive", help="Prefix used for the output capture directory and file names")
    return parser.parse_args()


if __name__ == "__main__":
    args = parse_args()
    sys.argv = [
        sys.argv[0],
        "--port",
        str(args.port),
        "--baud",
        str(args.baud),
        "--log-dir",
        str(args.log_dir),
        "--data-prefix",
        args.data_prefix,
    ]
    run_logger()
