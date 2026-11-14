# Firmware source

This directory holds the active ESP32 firmware for MAPril. It contains the main runtime logic for robot movement, sensing, data logging, and map capture.

## Main files

- `main.cpp` — overall robot loop and command handling
- `movement.cpp` — motor control, drive commands, and wheel motion logic
- `imu_mpu6050.cpp` — IMU acquisition and heading integration
- `lidar_tfluna.cpp` — TF-Luna range sensor driver and parsing
- `lidar_scan_motor.cpp` — stepper-controlled lidar sweep logic
- `map.cpp` — map-session data collection and position-aware lidar processing
- `controller_logic.cpp` — general controller behavior and state handling
- `speaker_sounds.cpp` — sound and notification trigger logic

## Notes

This folder is the primary runtime source for the robot firmware and is built through PlatformIO from the project root.
