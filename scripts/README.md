# Scripts

This folder contains the host-side helper scripts used to connect to the robot, capture Bluetooth serial data, and visualize saved map logs.

## Files

- `bluetooth_map_logger.py` — connects to the robot over BLE (by the name `MAPril_Robot`), issues commands, and saves incoming data to timestamped, indexed folders under `bluetooth_logs/`
- `autonomous_drive_logger.py` — convenience wrapper for capturing an autonomous-drive dump with the same naming pattern and data location
- `map_dump_visualizer.py` — parses saved map CSV dumps and generates the obstacle/travel plots used for analysis

## Typical usage

```bash
cd /Users/arthurmahu/Development/Mapping_Car
source .venv/bin/activate
python scripts/bluetooth_map_logger.py
python scripts/map_dump_visualizer.py
```
