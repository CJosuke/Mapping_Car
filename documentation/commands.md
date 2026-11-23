# MAPril Commands

## Python environment

```bash
cd /Users/arthurmahu/Development/Mapping_Car
source .venv/bin/activate
```

## Connect to the robot (BLE)

The robot and controller now talk over BLE (Nordic UART service). There is no pairing and no
`blueutil`/serial port step: the logger scans for the BLE name `MAPril_Robot` and connects. Only one
device can be connected to the robot at a time, so close the logger before using the controller.
On macOS, allow Bluetooth for your terminal app (System Settings > Privacy & Security > Bluetooth).

## Start the host BLE logger

```bash
cd /Users/arthurmahu/Development/Mapping_Car
source .venv/bin/activate
python scripts/bluetooth_map_logger.py
```

Options: `--name MAPril_Robot`, `--address <ble-address>` to skip scanning, `--scan-timeout 10`.

## Serial debugging over USB

```bash
screen /dev/cu.usbserial-XXXX 115200
```

(Use the robot's USB serial port from `pio device list`; the old `/dev/cu.MAPril_Robot` Bluetooth
port no longer exists.)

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
- `0` — disconnect BLE
- `K / L` — stop/start lidar stepper
- `V` — toggle live IMU/Lidar telemetry
- `J / M / T / C` — quick sounds
- `B / Y / Q` — quick sounds
- `R` — start/stop mapping session
- `G` — start/stop autonomous drive (map is sent when it stops)
- `P` — send map data over BLE
- `H` or `?` — help

## Robot mapping workflow

```bash
cd /Users/arthurmahu/Development/Mapping_Car
source .venv/bin/activate
python scripts/bluetooth_map_logger.py
```

Then send commands from the terminal to start mapping, move, and dump map logs. (The handheld
controller connects to the robot over BLE the same way, from its Help > Con menu.)
