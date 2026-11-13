# MAPril

MAPril is a two-wheel ESP32 robot for motion, sensing, and map generation. The current build uses a differential-drive chassis, an IMU, a TF-Luna lidar, a scan stepper, and Bluetooth/USB command control.

## Current hardware layout

The project uses these active GPIO assignments in the firmware:

| GPIO | Device      | Purpose         |
| ---- | ----------- | --------------- |
| 26   | Right motor | Right wheel IN1 |
| 27   | Right motor | Right wheel IN2 |
| 32   | Left motor  | Left wheel IN1  |
| 14   | Left motor  | Left wheel IN2  |
| 25   | Speaker     | audio output    |
| 21   | IMU         | SDA             |
| 22   | IMU         | SCL             |
| 16   | TF-Luna     | RX              |
| 17   | TF-Luna     | TX              |
| 18   | Scan motor  | stepper phase A |
| 19   | Scan motor  | stepper phase B |
| 23   | Scan motor  | stepper phase C |
| 4    | Scan motor  | stepper phase D |

For the full wiring reference, see [WIRING.md](WIRING.md).

## Current features

- Differential drive with independent left/right wheel control
- IMU pose + heading tracking
- TF-Luna distance measurements
- Lidar scan motor control for sweep-style sampling
- BluetoothSerial and USB serial input for commands
- SPIFFS-based map session storage
- CSV map dump over Bluetooth

## Command set

The robot accepts single-character commands over both serial and Bluetooth:

- W / A / S / D: forward, turn left, backward, turn right
- X: stop
- 1 / 2 / 3: speed level
- J / M / T / C: sound effects
- R: start/stop mapping session
- P: dump map data over Bluetooth
- H or ?: show help

## Build and upload

From the project root:

```bash
pio run
pio run -t upload
```

For monitoring:

```bash
pio device monitor -b 115200
```

## Bluetooth control

The robot advertises itself as `MAPril_Robot`.

Connect with:

```bash
blueutil --connect "MAPril_Robot"
```

Then open a serial terminal at the device port, for example:

```bash
screen -S mapimu /dev/cu.MAPril_Robot 115200
```

## Map storage

The project stores mapping sessions in the ESP32 SPIFFS filesystem using a session index and CSV point files:

- `/map_session`
- `/map_session_0001.csv` etc.
- `/map_sessions.idx`

When the robot is recording, it adds each lidar sample with IMU pose and scan metadata to the active session.

## Drive trim calibration

The current straight-line tuning for the chassis is a slight left bias:

- left wheel trim: +3%
- right wheel trim: -3%

This is the active calibration in the firmware and is intended to compensate for the observed leftward drift while keeping the correction small enough to remain safe and easy to tune.

## Notes

- GPIO numbers in the firmware are the source of truth for the current build.
- The mechanical and sensor hardware is treated as separate modules from the custom controller board.
- The scan motor is currently a provisional 4-wire stepper configuration and should be validated on the bench.
