# MAPril Commands

## Python environment

```bash
cd /Users/arthurmahu/Development/Mapping_Car
source .venv/bin/activate
```

## Bluetooth connect to the robot

```bash
cd /Users/arthurmahu/Development/Mapping_Car
source .venv/bin/activate
blueutil --connect "MAPril_Robot"
```

## Start the host Bluetooth logger / serial monitor

```bash
cd /Users/arthurmahu/Development/Mapping_Car
source .venv/bin/activate
python scripts/bluetooth_map_logger.py --port /dev/cu.MAPril_Robot --baud 115200
```

## Start terminal screen session for serial debugging

```bash
screen /dev/cu.MAPril_Robot 115200
```

To exit screen:

```bash
Ctrl-A, then Ctrl-D
```

## Build and upload the ESP32 firmware

```bash
cd /Users/arthurmahu/Development/Mapping_Car
pio run -t upload
```

Or just build:

```bash
cd /Users/arthurmahu/Development/Mapping_Car
pio run
```

## Regenerate the map visualizations from saved dumps

```bash
cd /Users/arthurmahu/Development/Mapping_Car
source .venv/bin/activate
python scripts/map_dump_visualizer.py
```

## Robot-side command shortcuts

These are the main robot commands sent over Bluetooth / serial while connected:

- `W / A / S / D` — move
- `X` — stop
- `1 / 2 / 3` — speed level
- `0` — disconnect Bluetooth
- `K / L` — stop/start lidar stepper
- `V` — toggle live IMU/Lidar telemetry
- `J / M / T / C` — quick sounds
- `B / Y / Q` — quick sounds
- `R` — start/stop mapping session
- `P` — send map data over Bluetooth
- `H` or `?` — help

## Useful BT pairing / connect commands

```bash
cd /Users/arthurmahu/Development/Mapping_Car
source .venv/bin/activate
bluetoothctl
```

Then inside bluetoothctl:

```bash
power on
agent on
default-agent
scan on
pair <MAC>
connect <MAC>
trust <MAC>
```

If you want to disconnect from the robot via macOS shell:

```bash
blueutil --disconnect "MAPril_Robot"
```

## Robot mapping workflow

```bash
cd /Users/arthurmahu/Development/Mapping_Car
source .venv/bin/activate
blueutil --connect "MAPril_Robot"
python scripts/bluetooth_map_logger.py --port /dev/cu.MAPril_Robot --baud 115200
```

Then send commands from the terminal or controller to start mapping, move, and dump map logs.
