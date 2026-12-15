# MAPril — Project Demo

## 1. Introduction

**MAPril** is an ESP32-based autonomous mapping robot and handheld controller platform.

The project combines:

- Differential-drive robot movement
- A lidar scanning platform
- TF-Luna distance sensing
- MPU6050 IMU sensing
- BLE communication
- A custom ST7789 touchscreen-style controller interface
- Host-side logging and map visualization
- Autonomous navigation experiments

---

## 2. Planning

### Project goals

1. Build a mobile sensing robot from practical hardware and modular firmware.
2. Allow control manually and through autonomous commands.
3. Record lidar, heading, and position data during mapping sessions.
4. Separate the robot and handheld controller for independent operation.
5. Build a usable UI for motion, map, sound, settings, and future apps.

### Current component diagram

```mermaid
flowchart LR
    classDef power fill:#f4a261,stroke:#264653,color:#111;
    classDef robot fill:#264653,stroke:#264653,color:#fff;
    classDef sensor fill:#2a9d8f,stroke:#264653,color:#fff;
    classDef control fill:#457b9d,stroke:#264653,color:#fff;
    classDef host fill:#8d99ae,stroke:#264653,color:#fff;

    Battery[Battery / Motor Supply]:::power --> Bridge[Motor H-Bridge]:::power
    Bridge --> Right[Right Motor]:::robot
    Bridge --> Left[Left Motor]:::robot

    ESP[Robot ESP32]:::robot --> Bridge
    ESP --> Speaker[Speaker]:::robot

    MPU[MPU6050 IMU]:::sensor -->|I2C: SDA 21, SCL 22| ESP
    Luna[TF-Luna Lidar]:::sensor -->|UART: 16 RX / 17 TX| ESP
    Stepper[4-Phase Lidar Stepper]:::sensor -->|18, 19, 23, 4| ESP

    ESP <-->|BLE UART: MAPril_Robot| Laptop[macOS + BLE Logger]:::host
    ESP <-->|BLE UART| Controller[AMOS RM Controller ESP32]:::control

    Controller --> Joy[Joystick]:::control
    Controller --> Display[ST7789 320x240]:::control
    Controller --> Cimu[Controller IMU]:::sensor

    Laptop --> CSV[CSV Map Capture]:::host
    Laptop --> Plot[Map Visualization]:::host
```

### Wiring summary

| Subsystem | GPIO connections |
|---|---|
| Right wheel | IN1 26, IN2 27 |
| Left wheel | IN1 32, IN2 14 |
| Speaker | 25 |
| Robot IMU | SDA 21, SCL 22 |
| TF-Luna | RX 16, TX 17 |
| Scan stepper | 18, 19, 23, 4 |
| Controller joystick | X 34, Y 35, button 27 |
| Controller display | CS 5, DC 21, RST 22, BL 4 |
| Controller IMU | SDA 26, SCL 25 |

The motor supply is separated from the ESP32 logic supply, with a common ground. Motor-decoupling capacitors and a bulk supply capacitor are identified as hardware fixes, not software features.

---

## 3. Process

### Development stages

1. **Basic PlatformIO firmware**
   - ESP32 build environment
   - GPIO and motor control foundations

2. **Hardware modules**
   - Differential wheel movement
   - MPU6050 pose/heading support
   - TF-Luna UART distance sampling
   - 4-phase lidar scanning stepper

3. **Mapping pipeline**
   - Session state and stop-point records
   - RAM-backed map storage/fallback
   - CSV dump generation
   - Host visualization scripts

4. **Communication migration**
   - Replaced Classic Bluetooth approach with NimBLE BLE UART
   - Added laptop logger, robot BLE server, and controller BLE client
   - Added partial-line buffering and disconnect diagnostics

5. **Controller UI**
   - Replaced OLED work with ST7789 320×240 UI
   - Added AMOS RM launcher with app-style tiles
   - Added proportional differential joystick control
   - Added MAPril, Dino, and Settings apps

6. **Hardware and reliability validation**
   - Motor soft-start/ramp
   - Stall and locomotion detection
   - BLE tuning and power-noise work

---

## 4. Setbacks

### BLE and power interference

Motor switching and current spikes caused BLE reliability concerns. The system needed:

- Maximum BLE transmit power
- Longer supervision timeout
- RSSI/disconnect logging
- Soft-start motor ramping
- Lower controller speed limits
- Hardware capacitor work
- Common-ground and power-separation review

### Communication framing

BLE notification boundaries do not correspond to complete command lines. Partial `#`, `!`, and `@` commands had to be buffered until newline framing arrived.

### Mapping reliability

The project encountered repeated scanning, incomplete dumps, and empty/late map payload states. The solution used:

- One-pass sweep control
- Alternating sweep direction memory
- RAM-only map fallback behavior
- MAP_BEGIN/MAP_END capture in the host logger
- Explicit stop/action logging

### Firmware/build instability

The ESP32 PlatformIO toolchain and controller code went through ELF/binary packaging, library, and API compatibility failures. These were resolved through clean rebuilds and compatibility updates.

### Position estimation

The IMU double-integrated position estimate is more uncertain than heading information. The map demo therefore emphasizes practical visualization and heading-based sampling rather than pretending the pose estimate is precise.

---

## 5. Compromises

- **No perfect odometry:** heading is more trusted than accumulated position.
- **Basic obstacle avoidance:** autonomous logic is functional as an experimental system, not a production navigation stack.
- **BLE instead of Classic Bluetooth:** BLE required a full protocol stack migration but gave a consistent mobile and controller workflow.
- **Drawn sprite UI:** custom simple pixel graphics were used instead of a font-heavy or image-heavy UI to conserve flash and RAM.
- **Landmark-focused demo:** live controller map streaming remains incomplete; laptop capture and CSV visualization are the primary validated mapping presentation.
- **Software refinements before final hardware:** several BLE, motor, and lidar fixes remain marked for complete hardware validation.
- **Joystick and IMU mapping:** orientation support is being designed around gravity-vector thresholds and joystick remapping rather than expensive sensor-fusion libraries.

---

## 6. Finished Results

### Robot firmware

- Differential wheel control with soft-start
- Three controller speed levels
- TF-Luna lidar sampling
- MPU6050 support
- Speaker actions
- Alternating one-pass lidar sweep behavior
- BLE UART command server
- Autonomous command handling
- Map session dump support
- Stall and locomotion logging

### Handheld controller

- 320×240 ST7789 UI
- AMOS RM launcher concept
- MAPril robot-control app
- Dino-run game app
- Settings app
- English, Spanish, and Kiswahili UI strings
- Brightness control
- Saturation control
- Orientation lock setting
- Controller accelerometer/IMU live tracker work
- Reusable app-style project structure

### Computer tools

- macOS Bleak-based BLE logger
- Robot discovery and connection handling
- Keyboard command interface
- Session log capture
- MAP_BEGIN/MAP_END CSV capture
- Map plotting/visualization script
- Legacy command-line flag compatibility

---

## 7. Features Demonstrated

### Manual control

The operator can command forward, reverse, left/right turns, stop, and three speed levels through the handheld controller or laptop logger.

### Mapping

The robot combines:

- TF-Luna range points
- IMU heading
- Lidar stepper angle
- Mapping session state
- CSV dump output

### Autonomous experiments

The robot accepts a target distance, performs obstacle-aware scans, turns toward clear sectors, and stops or reports completion.

### Controller app layout

The AMOS RM home screen contains three active app tiles:

- **MAPril control** — robot motion and features
- **Dino run** — independent runner game
- **Settings** — display, language, IMU, and orientation options

Other home slots remain available for later apps.

### Hardware diagnostics

The project logs:

- BLE disconnect reasons
- RSSI/link behavior
- Reset reasons
- Lidar sweep completion
- Autonomous action/state changes
- Locomotion/stall state

---

## 8. Future Improvements

### Highest priority

- Final laptop BLE discovery/reconnect reliability validation
- Motor-noise and disconnect validation with the recommended capacitors
- Live controller map rendering
- Continuous lidar sweeps in motion mode
- Robust IMU position estimation
- Real-time orientation switching and joystick remapping validation

### Robotics

- Closed-loop heading control
- Faster and repeatable obstacle avoidance
- Waypoint navigation
- EKF or complementary filter fusion
- Wheel encoder odometry
- Battery voltage monitoring
- Motor current sensing
- Mechanical stabilization of the lidar mast

### Software

- Persistent settings storage
- Controller settings brightness/contrast hardware validation
- Per-difficulty Dino highscores and help browser
- Binary BLE map protocol
- Controller map occupancy grid
- Error recovery after BLE reconnect
- Automated hardware test reports

### Physical hardware

- Shielded motor wiring
- 470–1000 µF motor-supply bulk capacitor
- 100 nF ceramics across motor terminals
- Separate regulated ESP32 power rail
- PCB/controller enclosure
- Cable strain relief
- Motor and sensor EMI protection

---

## Demo Summary

MAPril has progressed from a GPIO-based ESP32 robot to a modular sensing, communication, mapping, and handheld-controller platform. The strongest validated pieces are motor control, modular firmware, BLE architecture, custom controller UI, and host-side map capture. The remaining work is mainly hardware reliability, pose accuracy, live map streaming, and end-to-end autonomous validation.
