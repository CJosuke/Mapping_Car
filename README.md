# MAPril

MAPril is an ESP32-based robot platform for motion control, sensing, map generation, and controller-driven navigation. The current build combines differential-drive movement, IMU heading estimation, TF-Luna ranging, a lidar scan stepper, and command-based control over Bluetooth and USB serial.

## Project purpose

This repository contains the robot firmware, controller-side logic, and host-side scripts used to:

- drive the robot with simple control commands
- collect IMU and lidar data
- rotate the lidar scan platform and record obstacle data
- dump map sessions to a host computer over Bluetooth
- generate plotted obstacle and travel maps from recorded data

## Current hardware / wiring

The current firmware uses the following GPIO assignments as the source of truth for the active build:

| GPIO | Device      | Purpose         |
| ---- | ----------- | --------------- |
| 26   | Right motor | Right wheel IN1 |
| 27   | Right motor | Right wheel IN2 |
| 32   | Left motor  | Left wheel IN1  |
| 14   | Left motor  | Left wheel IN2  |
| 25   | Speaker     | Audio output    |
| 21   | IMU         | SDA             |
| 22   | IMU         | SCL             |
| 16   | TF-Luna     | RX              |
| 17   | TF-Luna     | TX              |
| 18   | Scan motor  | Stepper phase A |
| 19   | Scan motor  | Stepper phase B |
| 23   | Scan motor  | Stepper phase C |
| 4    | Scan motor  | Stepper phase D |

For the detailed wiring reference, see [documentation/WIRING.md](documentation/WIRING.md).

## Repository layout

- `src/` — robot firmware entry points and runtime logic
- `include/` — shared headers for movement, sensors, controller logic, and map support
- `controller/` — controller-side code and menu / screen logic
- `firmware_tests/` — focused hardware validation sketches
- `scripts/` — host-side Bluetooth logging and map visualization scripts
- `documentation/` — project documentation, wiring notes, commands, and task tracking
- `bluetooth_logs/` — saved Bluetooth logs and generated map outputs

## Features

- Differential drive and wheel control
- IMU pose and heading tracking
- TF-Luna distance sampling
- Lidar stepper sweep logic
- BLE and USB serial command input
- Map session recording and CSV export
- Real-time robot telemetry toggles
- Host-side map visualization and graph generation

## Build and upload

From the project root:

```bash
cd /Users/arthurmahu/Development/Mapping_Car
pio run
pio run -t upload
```

Monitor the serial output:

```bash
cd /Users/arthurmahu/Development/Mapping_Car
pio device monitor -b 115200
```

## Python environment

This project uses a local Python virtual environment for the host-side Bluetooth and plotting tools.

```bash
cd /Users/arthurmahu/Development/Mapping_Car
source .venv/bin/activate
```

## BLE workflow

The robot advertises itself over BLE (Nordic UART service) as `MAPril_Robot`. There is no pairing and no `blueutil` step: the logger scans for that name and connects. Only one device can be connected at a time, so close the logger before using the handheld controller.

On macOS, turn Bluetooth on and allow your terminal app under System Settings > Privacy & Security > Bluetooth.

Start the host logger:

```bash
cd /Users/arthurmahu/Development/Mapping_Car
source .venv/bin/activate
python scripts/bluetooth_map_logger.py
```

Options: `--name MAPril_Robot`, `--address <ble-address>` to skip scanning, `--scan-timeout 10`.

For raw USB serial debugging use the monitor from the section above (`pio device monitor -b 115200`).

## Robot command set

The robot accepts single-character commands over serial and Bluetooth.

| Command                                 | Action                            |
| --------------------------------------- | --------------------------------- |
| `W`                                     | Forward                           |
| `A`                                     | Turn left                         |
| `S`                                     | Backward                          |
| `D`                                     | Turn right                        |
| `X`                                     | Stop                              |
| `1` / `2` / `3`                         | Speed level                       |
| `K` / `L`                               | Start / stop lidar stepper        |
| `V`                                     | Toggle live IMU / lidar telemetry |
| `J` / `M` / `T` / `C` / `B` / `Y` / `Q` | Sound effects                     |
| `R`                                     | Start / stop mapping session      |
| `P`                                     | Dump map data over Bluetooth      |
| `H` / `?`                               | Show help                         |
| `0`                                     | Disconnect Bluetooth              |

## Mapping flow

Typical workflow for a mapping session:

```bash
cd /Users/arthurmahu/Development/Mapping_Car
source .venv/bin/activate
python scripts/bluetooth_map_logger.py
```

Then issue movement and mapping commands from the terminal or controller, and dump the saved map data using `P` / `R` as needed. Data is collected into the `bluetooth_logs/` directory and can be visualized with the plotting script.

## Map visualization

Generate plots from the saved map dump files:

```bash
cd /Users/arthurmahu/Development/Mapping_Car
source .venv/bin/activate
python scripts/map_dump_visualizer.py
```

This script parses recorded CSV data, reconstructs robot-relative obstacle positions from IMU heading and lidar distance, and creates saved graphs in the `bluetooth_logs/` output area.

## Notes

- The firmware GPIO map is the source of truth for the current hardware revision.
- The robot uses IMU heading as part of obstacle localization rather than relying on raw stepper count alone.
- The current work emphasizes live robot sensing, map reconstruction, and controller/menu behavior for operation from a separate controller device.
- For the exact on-device command list and quick-start examples, see [documentation/commands.md](documentation/commands.md).
