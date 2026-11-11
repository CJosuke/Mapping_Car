# Hardware component test firmware

Each folder in this directory is a standalone PlatformIO project for testing one hardware block or a small combination of blocks.

Use them one at a time on the ESP32:

1. Open the folder you want to test.
2. Run `pio run -t upload` inside that folder.
3. Open the serial monitor with `pio device monitor -b 115200`.

The test targets are:

- `imu_test` - IMU only
- `speaker_test` - speaker only
- `h_bridge_test` - wheel motors only
- `tf_luna_test` - TF-Luna lidar only
- `tf_luna_motor_test` - lidar scan motor only
- `tf_luna_and_motor_test` - lidar + lidar motor
- `tf_luna_motor_imu_test` - lidar + lidar motor + IMU

These are intentionally isolated so a single fault can be diagnosed without the rest of the robot being active.
