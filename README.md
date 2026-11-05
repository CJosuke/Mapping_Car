# MAPril

## Project Goal

MAPril is a two-wheel ESP32 robot project focused on building a simple real-time environment map while driving.

The platform combines:

- Differential drive using an H-bridge and two DC wheel motors
- MPU6050 IMU for robot pose baseline and motion-relative tracking inputs
- TF-Luna lidar for range measurements
- A dedicated lidar scan motor (same controller) to sweep range data
- A speaker for robot-style sound feedback (instead of OLED face animations)
- Serial and Bluetooth command control

Primary objective:

- Convert robot motion + lidar scans into a reusable map data stream for navigation features that will be added later.

## Current Implementation

Current baseline in this repository includes:

- Modular movement subsystem with a basic 3-parameter movement API
  - left wheel direction
  - right wheel direction
  - speed/power
- Controller logic parser with baseline command set:
  - Motion: W, A, S, D
  - Stop: X
  - Speed: 1, 2, 3
  - Sounds: J, M, T, C
  - Mapping session toggle (start/stop): R
  - Map dump over Bluetooth: P
  - Help: H or ?
- Speaker command module with robot-like sound profiles:
  - Happy
  - Mad
  - Thinking
  - Curious
- MPU6050 module with:
  - initialization
  - initial zero calibration
  - getX/getY/getZ access
  - yaw estimate from gyro Z integration (heading for map transform)
- TF-Luna lidar module with:
  - frame parsing
  - distance/signal/temperature reads
- Lidar scan motor module:
  - start
  - move motor direction and speed
  - stop
- Mapping module:
  - ingests lidar distance + IMU pose + lidar motor step index
  - converts samples to 2D map points
  - stores latest points in a rolling buffer
    - persists map points to indexed session files (SPIFFS)

## Hardware Setup

### 1) Core Controller

- ESP32 development board (configured as esp32dev in PlatformIO)

### 2) Drive Motors and H-bridge

- Two wheel motors (left/right)
- Existing H-bridge driver (same one previously used)

Default drive pin mapping in code:

- Right IN1: GPIO 26
- Right IN2: GPIO 27
- Left IN1: GPIO 32
- Left IN2: GPIO 14

Power notes:

- Use a proper motor supply for the H-bridge/motors
- Share ground between motor power, H-bridge, sensors, and ESP32
- Do not power wheel motors from ESP32 5V/3V3 rails directly

### 3) MPU6050 (I2C)

Typical wiring:

- VCC -> 3V3 (or per your module specification)
- GND -> GND
- SDA -> ESP32 SDA
- SCL -> ESP32 SCL

This code initializes Wire with board-default I2C pins.

### 4) TF-Luna Lidar (UART)

Default UART mapping:

- Lidar RX -> ESP32 TX2 (GPIO 17)
- Lidar TX -> ESP32 RX2 (GPIO 16)
- Baud: 115200

Important:

- Confirm voltage compatibility on UART lines (many TF-Luna modules are 5V powered but UART logic can vary by module/revision)

### 5) Lidar Scan Motor (H-bridge channels)

Default pin mapping:

- Scan IN1: GPIO 33
- Scan IN2: GPIO 13

### 6) Speaker

Default mapping:

- Speaker pin: GPIO 25

Use a transistor/amplifier stage if your speaker needs more current than a direct GPIO-safe buzzer style load.

## Software Setup

1. Install PlatformIO in VS Code.
2. Open this folder:
   - MAPril
3. Build:
   - pio run
4. Upload:
   - pio run -t upload
5. Open monitor:
   - pio device monitor -b 115200

## Mapping Data Flow

The map subsystem currently:

- accepts lidar distance in cm
- accepts IMU pose input (x, y, z, heading)
- accepts lidar motor step index
- computes a scan angle from step index
- transforms local scan point into world XY
- stores the resulting point for downstream planning/visualization
- records only while mapping session is ON

## Map Data Storage

- Persistent map data prefix (on ESP32): /map_session
- Storage backend: SPIFFS
- Format: CSV
- One row per mapped lidar sample
- Session naming convention: /map_session_0001.csv, /map_session_0002.csv, ...
- Session index tracker file: /map_sessions.idx

## Mapping Session Control

- Press R once to start a new mapping session.
- Press R again to stop and finalize that session file.
- Press P to stream the currently buffered map points over Bluetooth as CSV.

## Maintenance Policy

This README is a living document and should be updated whenever any of these change:

- pin assignments
- command set
- sensor configuration
- mapping logic
- build or upload steps

Recommended update checklist after each feature change:

- Update Goal section if architecture changes
- Update Current Implementation to reflect actual modules/functions
- Update Hardware Setup pin tables if wiring assumptions changed
- Update command list and setup steps if behavior changed
