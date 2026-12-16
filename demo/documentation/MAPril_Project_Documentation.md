# MAPril — Project Documentation

## Project Information

- **Project:** MAPril
- **Student:** Arthur Mahu
- **Repository:** Mapping_Car
- **Date:** December 2026
- **Status:** Data collection and controller/software prototype completed; semi-autonomous control and full hardware reliability remain in development.
- **Permission:** The project documentation may be shared without names to later student projects.

# 1. Project Overview and Physical Artifact

MAPril is an ESP32-based robot with differential-drive wheels, a TF-Luna lidar on a rotating stepper platform, MPU6050 motion sensing, a speaker, BLE control, a host logger, and a separate AMOS RM handheld controller. The main evidence of a working system is successful CSV and plot generation from lidar, heading, stepper, and travel data.

**Minimum physical overview photo:** no physical artifact overview photo was present in the repository during generation. Add a clear photo of the assembled robot, controller, H-bridge, motor supply, and wiring before the final hand-in. The following map evidence is available now:

- [Travel map](images/travel_map_190750.png)
- [2D obstacle map](images/obstacle_map_2d_190750.png)
- [3D obstacle map](images/obstacle_map_3d_190750.png)
- [Distance histogram](images/distance_histogram_190750.png)

# 2. Hardware Components

| Component | Role | Current connection |
|---|---|---|
| ESP32 robot MCU | Firmware, BLE, sensor UART/I2C, motor PWM | Main robot controller |
| H-bridge | Wheel motor output | Right IN1 26, IN2 27; left IN1 32, IN2 14 |
| Right/left motors | Differential motion | H-bridge outputs |
| MPU6050 robot IMU | Heading, acceleration, pose support | SDA 21, SCL 22 |
| TF-Luna lidar | Distance data | ESP32 UART RX 16, TX 17 |
| 4-phase scan stepper | Sweep lidar | 18, 19, 23, 4 |
| Speaker | State/sound output | 25 |
| ESP32 controller | Handheld UI and joystick firmware | GPIO X 34, Y 35, button 27 |
| ST7789 | 320×240 controller display | CS 5, DC 21, RST 22, BL 4 |
| Controller MPU6050 | Tilt and gyro/acceleration display | SDA 26, SCL 25 |
| Mac host | BLE logger, CSV capture, plotting | Bleak/Python |

# 3. Block Diagram and Wiring

```mermaid
flowchart LR
    PWR[Battery / motor supply] --> BRIDGE[Motor H-bridge]
    BRIDGE --> RM[Right motor]
    BRIDGE --> LM[Left motor]
    LOGIC[Logic supply / common ground] --> RESP[Robot ESP32]
    RESP --> BRIDGE
    RESP --> SPEAKER[Speaker]
    RIMU[MPU6050] -->|I2C| RESP
    LUNA[TF-Luna] -->|UART| RESP
    STEP[Scan stepper] --> RESP
    RESP <-->|BLE UART| HOST[macOS logger]
    RESP <-->|BLE UART| CTRL[AMOS RM ESP32]
    CTRL --> JOY[Joystick]
    CTRL --> LCD[ST7789]
    CTRL --> CIMU[Controller IMU]
```

The motor supply must not share an unprotected logic rail. A 470–1000 µF bulk capacitor should be near the H-bridge supply input. 100 nF ceramic capacitors are recommended across each motor terminal. Wiring should keep motor-return currents away from BLE, I2C, and sensor traces.

# 4. Libraries and Software Tools

### Robot/controller

- PlatformIO
- Arduino ESP32 framework
- NimBLE-Arduino
- Adafruit GFX
- Adafruit ST7735/ST7789
- Arduino `Wire`
- Preferences
- SPI

### Host

- Python 3
- Bleak for macOS BLE discovery and characteristics
- Matplotlib for map plots
- NumPy/Pandas-style CSV processing as used by the visualizer
- python-pptx and ReportLab for this deliverable package

The firmware also contains project-authored modules: movement, lidar, IMU, mapping, autonomous logic, BLE server/client, controller app, Dino game, settings, language, and color utilities.

# 5. Self-Designed and Original Work

The project used libraries for hardware access, but several integration and original problem-solving layers were designed by the student:

- differential-drive soft-start and direction ramping;
- a `#left,right` joystick command format;
- partial BLE-line buffering and command timeout;
- alternating 360-degree lidar sweep behavior;
- map session/stop-point state handling;
- MAP_BEGIN/MAP_END capture in the host logger;
- IMU heading + lidar angle/distance obstacle-coordinate reconstruction;
- RAM-backed map fallback behavior;
- controller app/module separation;
- AMOS RM app launcher and custom icon rendering;
- Settings language, brightness, saturation, gyro/acceleration, and lock controls;
- BLE disconnect diagnostics and RSSI/link reporting;
- semi-autonomous obstacle-sector selection.

These additions go beyond a simple motor tutorial or basic sensor example.

# 6. Skills Learned and Iterative Process

### Skills learned

- ESP32 GPIO and PWM configuration
- I2C and UART sensor communication
- H-bridge and motor-direction control
- BLE service/characteristic architecture
- macOS BLE scanning through Bleak
- SPI display rendering
- joystick calibration and proportional differential control
- sensor-to-coordinate transformations
- CSV parsing and map plotting
- interruption-safe command parsing
- power/noise diagnosis
- iterative firmware rebuilding and hardware testing

### Iterative process

1. Establish basic robot GPIO and motor control.
2. Add sensors and one-module-at-a-time testing.
3. Build a serial/BLE command interface.
4. Collect a first map capture and visualize it.
5. Add stop points and map dumps.
6. Attempt fully autonomous direction selection.
7. Replace Classic Bluetooth assumptions with BLE.
8. Separate controller firmware and UI.
9. Add motor soft-start and link diagnostics.
10. Diagnose power and radio failures with capacitors and supply changes.
11. Create a documentation and demo package.

# 7. Initial Testing and Test Outcomes

### Motor testing

Initial tests checked forward, reverse, left/right response, direction consistency, and differential power. Later tests added ramping and stall warnings. Motor current disturbed the radio and power system before final hardware isolation was complete.

### Sensor testing

TF-Luna range samples, MPU6050 heading/acceleration reads, and lidar stepper position were tested independently and combined for map captures. Data stability improved when motion was controlled and vibration was reduced.

### Mapping testing

Multiple captures were produced. The 2D map showed lidar hits in relation to the start frame, the 3D map added vertical display context, the travel map showed approximate motion, and a histogram showed ranging distribution.

### BLE testing

The laptop logger could discover the robot when it advertised as `MAPril_Robot`. It later handled notification chunking, CSV capture, and disconnect status. The handheld controller scan/connect flow was also implemented but less consistent under motor load.

# 8. Ideas That Did Not Pan Out or Need Revision

- **One BLE upload as a universal remote-control solution:** the Classic-to-BLE migration changed protocol assumptions and needed new discovery and framing code.
- **Raw PWM steps:** immediate full power steps caused worse electrical noise and stall behavior; ramped power replaced them.
- **Perfect double-integrated position:** drift accumulated too rapidly for exact world maps.
- **Continuous one-direction lidar sweeping:** repeated sweeps did not satisfy alternating-direction and low-speed use. Alternation was implemented and hardware re-testing remains.
- **A first controller prototype that was stable under motors:** menu and BLE code worked in pieces, but motor noise and power distribution prevented consistent end-to-end validation.
- **Assuming the original ESP32 boards were permanently usable:** multiple boards shorted or failed during early motor testing. Correct power separation and supply protection are mandatory.
- **Live controller mapping:** concept and BLE/telemetry hooks exist, but the controller occupancy-grid stream is not complete.

# 9. Hardware Changes and Lessons Learned

### Hardware changes required

- Add bulk and local decoupling capacitance.
- Use a supply able to deliver motor stall current.
- Isolate motor voltage from logic voltage as much as practical.
- Verify H-bridge ground and motor polarity before firmware tests.
- Protect the ESP32 against shorts and supply collapse.
- Keep motor wires and sensor/BLE wiring physically separated.
- Replace damaged ESP32 boards and verify 3.3V and BLE behavior before motion testing.

### Lessons learned

- Firmware BLE stability cannot be tested independently from power hardware.
- A shared ground does not remove motor voltage transients by itself.
- Small robots can collect useful data even if exact position is approximate.
- Heading is more stable evidence than double-integrated position in the current system.
- Command boundaries must be defined by application framing, not radio packets.
- A controller app is a separate reliability system, not an accessory to the robot firmware.
- Semi-autonomous behavior needs encoder or stronger fusion validation before it can be called reliable.
- Documentation should preserve failed experiments and electrical root causes, not only successful screenshots.

# 10. Results, Work Breakdown, and Future Work

### Work breakdown

This repository reflects a solo implementation by **Arthur Mahu**. The project work included all hardware integration, firmware, BLE migration, controller UI, host scripts, mapping visualization, testing, debugging, and documentation.

### Finished results

- Working robot motion modules.
- Working lidar and IMU data-read modules.
- CSV map capture and plotting examples.
- BLE robot, controller, and laptop infrastructure.
- Controller app/UI prototype.
- Semi-autonomous state-machine implementation.
- A repeatable record of setbacks and planned corrections.

### Future work

1. Install and verify proper motor power capacitors and supply separation.
2. Replace or add wheel encoders.
3. Implement complementary/Kalman-style fusion.
4. Add continuous live lidar streaming to the controller.
5. Build a controller-side occupancy grid.
6. Run closed-loop autonomous route tests in a controlled room.
7. Add persistent settings and map/session metadata.
8. Replace rough electrical components and wiring with a protected PCB/enclosure.

# Appendix A — Physical Photos

The repository did not contain a supplied physical overview photo. Insert the following before demo hand-in:

1. One wide overview photo of the complete assembled robot.
2. One close-up of motor/H-bridge power wiring and capacitors.
3. One close-up of TF-Luna and lidar stepper.
4. One photo of the handheld controller and display.
5. One photo of a representative laptop map output.

# Appendix B — Relevant Existing Evidence

- Travel map: `images/travel_map_190750.png`
- 2D obstacle map: `images/obstacle_map_2d_190750.png`
- 3D obstacle map: `images/obstacle_map_3d_190750.png`
- Distance histogram: `images/distance_histogram_190750.png`

# 11.1 10. Hardware Architecture in Detail

System boundaries, power domains, and communication paths are described below.

## Purpose
- Define the role of 10. hardware architecture in detail in MAPril.
- Separate successful behavior from unresolved hardware risk.
- Preserve implementation evidence for later student projects.
- Identify tests that should be repeated before the system is considered complete.

## Implementation
- The implementation is part of the ESP32, controller, host, or mechanical integration depending on the subsystem.
- Configuration values are kept near the relevant firmware module.
- The system favors observable state and diagnostics over hidden behavior.
- Failure modes are logged or reflected in the user interface where practical.
- The implementation was reviewed together with wiring and power constraints.

## Initial Testing
- Test each subsystem independently before combined motion or radio tests.
- Record serial output for each startup, reset, and failure state.
- Compare repeated runs instead of relying on one successful demonstration.
- Inspect values under no motion, low motion, and motor-load conditions.
- Mark evidence as verified, partially verified, or only software-implemented.

## Observed Result
- The project reached a functioning prototype stage for many modules.
- Some modules were software-correct but hardware-sensitive.
- Data collection and plotting demonstrated the end-to-end sensing pipeline.
- BLE and motor reliability depended on power quality and repeated validation.
- Semi-autonomous behavior remained experimental rather than production-grade.

## Challenges
- Multiple subsystems share timing, GPIO, power, and radio resources.
- Noise and short circuits can change behavior beyond the source module.
- Partial hardware evidence can be mistaken for complete system validation.
- Approximate sensors require calibration and drift awareness.
- Later changes can invalidate earlier test assumptions.

## Lessons Learned
- Make one change at a time and record it in logs or commit history.
- Validate with the final power arrangement before evaluating radio reliability.
- Keep sensor frames and units explicit in code and documentation.
- Separate prototype functionality from safely demonstrated functionality.
- Preserve failed experiments because they prevent repeated mistakes.

## Future Improvement
- Add dedicated test artifacts for this subsystem.
- Automate the test and record repeatable measurements.
- Improve power, isolation, and observability before final integration.
- Validate at least one full hardware run with the final revision.
- Update this section with actual measured results after validation.

# 11.2 11. Robot Electrical Power Architecture

The robot has logic and motor loads that must be designed as separate load domains.

## Purpose
- Define the role of 11. robot electrical power architecture in MAPril.
- Separate successful behavior from unresolved hardware risk.
- Preserve implementation evidence for later student projects.
- Identify tests that should be repeated before the system is considered complete.

## Implementation
- The implementation is part of the ESP32, controller, host, or mechanical integration depending on the subsystem.
- Configuration values are kept near the relevant firmware module.
- The system favors observable state and diagnostics over hidden behavior.
- Failure modes are logged or reflected in the user interface where practical.
- The implementation was reviewed together with wiring and power constraints.

## Initial Testing
- Test each subsystem independently before combined motion or radio tests.
- Record serial output for each startup, reset, and failure state.
- Compare repeated runs instead of relying on one successful demonstration.
- Inspect values under no motion, low motion, and motor-load conditions.
- Mark evidence as verified, partially verified, or only software-implemented.

## Observed Result
- The project reached a functioning prototype stage for many modules.
- Some modules were software-correct but hardware-sensitive.
- Data collection and plotting demonstrated the end-to-end sensing pipeline.
- BLE and motor reliability depended on power quality and repeated validation.
- Semi-autonomous behavior remained experimental rather than production-grade.

## Challenges
- Multiple subsystems share timing, GPIO, power, and radio resources.
- Noise and short circuits can change behavior beyond the source module.
- Partial hardware evidence can be mistaken for complete system validation.
- Approximate sensors require calibration and drift awareness.
- Later changes can invalidate earlier test assumptions.

## Lessons Learned
- Make one change at a time and record it in logs or commit history.
- Validate with the final power arrangement before evaluating radio reliability.
- Keep sensor frames and units explicit in code and documentation.
- Separate prototype functionality from safely demonstrated functionality.
- Preserve failed experiments because they prevent repeated mistakes.

## Future Improvement
- Add dedicated test artifacts for this subsystem.
- Automate the test and record repeatable measurements.
- Improve power, isolation, and observability before final integration.
- Validate at least one full hardware run with the final revision.
- Update this section with actual measured results after validation.

# 11.3 12. Motor Driver and Wheel Control

Differential movement is implemented through signed left/right PWM targets.

## Purpose
- Define the role of 12. motor driver and wheel control in MAPril.
- Separate successful behavior from unresolved hardware risk.
- Preserve implementation evidence for later student projects.
- Identify tests that should be repeated before the system is considered complete.

## Implementation
- The implementation is part of the ESP32, controller, host, or mechanical integration depending on the subsystem.
- Configuration values are kept near the relevant firmware module.
- The system favors observable state and diagnostics over hidden behavior.
- Failure modes are logged or reflected in the user interface where practical.
- The implementation was reviewed together with wiring and power constraints.

## Initial Testing
- Test each subsystem independently before combined motion or radio tests.
- Record serial output for each startup, reset, and failure state.
- Compare repeated runs instead of relying on one successful demonstration.
- Inspect values under no motion, low motion, and motor-load conditions.
- Mark evidence as verified, partially verified, or only software-implemented.

## Observed Result
- The project reached a functioning prototype stage for many modules.
- Some modules were software-correct but hardware-sensitive.
- Data collection and plotting demonstrated the end-to-end sensing pipeline.
- BLE and motor reliability depended on power quality and repeated validation.
- Semi-autonomous behavior remained experimental rather than production-grade.

## Challenges
- Multiple subsystems share timing, GPIO, power, and radio resources.
- Noise and short circuits can change behavior beyond the source module.
- Partial hardware evidence can be mistaken for complete system validation.
- Approximate sensors require calibration and drift awareness.
- Later changes can invalidate earlier test assumptions.

## Lessons Learned
- Make one change at a time and record it in logs or commit history.
- Validate with the final power arrangement before evaluating radio reliability.
- Keep sensor frames and units explicit in code and documentation.
- Separate prototype functionality from safely demonstrated functionality.
- Preserve failed experiments because they prevent repeated mistakes.

## Future Improvement
- Add dedicated test artifacts for this subsystem.
- Automate the test and record repeatable measurements.
- Improve power, isolation, and observability before final integration.
- Validate at least one full hardware run with the final revision.
- Update this section with actual measured results after validation.

# 11.4 13. TF-Luna Ranging Subsystem

TF-Luna range data is associated with the sweep angle and session state.

## Purpose
- Define the role of 13. tf-luna ranging subsystem in MAPril.
- Separate successful behavior from unresolved hardware risk.
- Preserve implementation evidence for later student projects.
- Identify tests that should be repeated before the system is considered complete.

## Implementation
- The implementation is part of the ESP32, controller, host, or mechanical integration depending on the subsystem.
- Configuration values are kept near the relevant firmware module.
- The system favors observable state and diagnostics over hidden behavior.
- Failure modes are logged or reflected in the user interface where practical.
- The implementation was reviewed together with wiring and power constraints.

## Initial Testing
- Test each subsystem independently before combined motion or radio tests.
- Record serial output for each startup, reset, and failure state.
- Compare repeated runs instead of relying on one successful demonstration.
- Inspect values under no motion, low motion, and motor-load conditions.
- Mark evidence as verified, partially verified, or only software-implemented.

## Observed Result
- The project reached a functioning prototype stage for many modules.
- Some modules were software-correct but hardware-sensitive.
- Data collection and plotting demonstrated the end-to-end sensing pipeline.
- BLE and motor reliability depended on power quality and repeated validation.
- Semi-autonomous behavior remained experimental rather than production-grade.

## Challenges
- Multiple subsystems share timing, GPIO, power, and radio resources.
- Noise and short circuits can change behavior beyond the source module.
- Partial hardware evidence can be mistaken for complete system validation.
- Approximate sensors require calibration and drift awareness.
- Later changes can invalidate earlier test assumptions.

## Lessons Learned
- Make one change at a time and record it in logs or commit history.
- Validate with the final power arrangement before evaluating radio reliability.
- Keep sensor frames and units explicit in code and documentation.
- Separate prototype functionality from safely demonstrated functionality.
- Preserve failed experiments because they prevent repeated mistakes.

## Future Improvement
- Add dedicated test artifacts for this subsystem.
- Automate the test and record repeatable measurements.
- Improve power, isolation, and observability before final integration.
- Validate at least one full hardware run with the final revision.
- Update this section with actual measured results after validation.

# 11.5 14. Lidar Scan Mechanism

A 4-phase stepper rotates the lidar and provides sweep angle evidence.

## Purpose
- Define the role of 14. lidar scan mechanism in MAPril.
- Separate successful behavior from unresolved hardware risk.
- Preserve implementation evidence for later student projects.
- Identify tests that should be repeated before the system is considered complete.

## Implementation
- The implementation is part of the ESP32, controller, host, or mechanical integration depending on the subsystem.
- Configuration values are kept near the relevant firmware module.
- The system favors observable state and diagnostics over hidden behavior.
- Failure modes are logged or reflected in the user interface where practical.
- The implementation was reviewed together with wiring and power constraints.

## Initial Testing
- Test each subsystem independently before combined motion or radio tests.
- Record serial output for each startup, reset, and failure state.
- Compare repeated runs instead of relying on one successful demonstration.
- Inspect values under no motion, low motion, and motor-load conditions.
- Mark evidence as verified, partially verified, or only software-implemented.

## Observed Result
- The project reached a functioning prototype stage for many modules.
- Some modules were software-correct but hardware-sensitive.
- Data collection and plotting demonstrated the end-to-end sensing pipeline.
- BLE and motor reliability depended on power quality and repeated validation.
- Semi-autonomous behavior remained experimental rather than production-grade.

## Challenges
- Multiple subsystems share timing, GPIO, power, and radio resources.
- Noise and short circuits can change behavior beyond the source module.
- Partial hardware evidence can be mistaken for complete system validation.
- Approximate sensors require calibration and drift awareness.
- Later changes can invalidate earlier test assumptions.

## Lessons Learned
- Make one change at a time and record it in logs or commit history.
- Validate with the final power arrangement before evaluating radio reliability.
- Keep sensor frames and units explicit in code and documentation.
- Separate prototype functionality from safely demonstrated functionality.
- Preserve failed experiments because they prevent repeated mistakes.

## Future Improvement
- Add dedicated test artifacts for this subsystem.
- Automate the test and record repeatable measurements.
- Improve power, isolation, and observability before final integration.
- Validate at least one full hardware run with the final revision.
- Update this section with actual measured results after validation.

# 11.6 15. Robot MPU6050 IMU

The robot IMU provides heading and motion-related sensor evidence.

## Purpose
- Define the role of 15. robot mpu6050 imu in MAPril.
- Separate successful behavior from unresolved hardware risk.
- Preserve implementation evidence for later student projects.
- Identify tests that should be repeated before the system is considered complete.

## Implementation
- The implementation is part of the ESP32, controller, host, or mechanical integration depending on the subsystem.
- Configuration values are kept near the relevant firmware module.
- The system favors observable state and diagnostics over hidden behavior.
- Failure modes are logged or reflected in the user interface where practical.
- The implementation was reviewed together with wiring and power constraints.

## Initial Testing
- Test each subsystem independently before combined motion or radio tests.
- Record serial output for each startup, reset, and failure state.
- Compare repeated runs instead of relying on one successful demonstration.
- Inspect values under no motion, low motion, and motor-load conditions.
- Mark evidence as verified, partially verified, or only software-implemented.

## Observed Result
- The project reached a functioning prototype stage for many modules.
- Some modules were software-correct but hardware-sensitive.
- Data collection and plotting demonstrated the end-to-end sensing pipeline.
- BLE and motor reliability depended on power quality and repeated validation.
- Semi-autonomous behavior remained experimental rather than production-grade.

## Challenges
- Multiple subsystems share timing, GPIO, power, and radio resources.
- Noise and short circuits can change behavior beyond the source module.
- Partial hardware evidence can be mistaken for complete system validation.
- Approximate sensors require calibration and drift awareness.
- Later changes can invalidate earlier test assumptions.

## Lessons Learned
- Make one change at a time and record it in logs or commit history.
- Validate with the final power arrangement before evaluating radio reliability.
- Keep sensor frames and units explicit in code and documentation.
- Separate prototype functionality from safely demonstrated functionality.
- Preserve failed experiments because they prevent repeated mistakes.

## Future Improvement
- Add dedicated test artifacts for this subsystem.
- Automate the test and record repeatable measurements.
- Improve power, isolation, and observability before final integration.
- Validate at least one full hardware run with the final revision.
- Update this section with actual measured results after validation.

# 11.7 16. Speaker and User-Feedback Subsystem

Speaker states communicate operational and warning conditions.

## Purpose
- Define the role of 16. speaker and user-feedback subsystem in MAPril.
- Separate successful behavior from unresolved hardware risk.
- Preserve implementation evidence for later student projects.
- Identify tests that should be repeated before the system is considered complete.

## Implementation
- The implementation is part of the ESP32, controller, host, or mechanical integration depending on the subsystem.
- Configuration values are kept near the relevant firmware module.
- The system favors observable state and diagnostics over hidden behavior.
- Failure modes are logged or reflected in the user interface where practical.
- The implementation was reviewed together with wiring and power constraints.

## Initial Testing
- Test each subsystem independently before combined motion or radio tests.
- Record serial output for each startup, reset, and failure state.
- Compare repeated runs instead of relying on one successful demonstration.
- Inspect values under no motion, low motion, and motor-load conditions.
- Mark evidence as verified, partially verified, or only software-implemented.

## Observed Result
- The project reached a functioning prototype stage for many modules.
- Some modules were software-correct but hardware-sensitive.
- Data collection and plotting demonstrated the end-to-end sensing pipeline.
- BLE and motor reliability depended on power quality and repeated validation.
- Semi-autonomous behavior remained experimental rather than production-grade.

## Challenges
- Multiple subsystems share timing, GPIO, power, and radio resources.
- Noise and short circuits can change behavior beyond the source module.
- Partial hardware evidence can be mistaken for complete system validation.
- Approximate sensors require calibration and drift awareness.
- Later changes can invalidate earlier test assumptions.

## Lessons Learned
- Make one change at a time and record it in logs or commit history.
- Validate with the final power arrangement before evaluating radio reliability.
- Keep sensor frames and units explicit in code and documentation.
- Separate prototype functionality from safely demonstrated functionality.
- Preserve failed experiments because they prevent repeated mistakes.

## Future Improvement
- Add dedicated test artifacts for this subsystem.
- Automate the test and record repeatable measurements.
- Improve power, isolation, and observability before final integration.
- Validate at least one full hardware run with the final revision.
- Update this section with actual measured results after validation.

# 11.8 17. Robot BLE Server

The robot exposes a Nordic-UART-style BLE service with RX and TX characteristics.

## Purpose
- Define the role of 17. robot ble server in MAPril.
- Separate successful behavior from unresolved hardware risk.
- Preserve implementation evidence for later student projects.
- Identify tests that should be repeated before the system is considered complete.

## Implementation
- The implementation is part of the ESP32, controller, host, or mechanical integration depending on the subsystem.
- Configuration values are kept near the relevant firmware module.
- The system favors observable state and diagnostics over hidden behavior.
- Failure modes are logged or reflected in the user interface where practical.
- The implementation was reviewed together with wiring and power constraints.

## Initial Testing
- Test each subsystem independently before combined motion or radio tests.
- Record serial output for each startup, reset, and failure state.
- Compare repeated runs instead of relying on one successful demonstration.
- Inspect values under no motion, low motion, and motor-load conditions.
- Mark evidence as verified, partially verified, or only software-implemented.

## Observed Result
- The project reached a functioning prototype stage for many modules.
- Some modules were software-correct but hardware-sensitive.
- Data collection and plotting demonstrated the end-to-end sensing pipeline.
- BLE and motor reliability depended on power quality and repeated validation.
- Semi-autonomous behavior remained experimental rather than production-grade.

## Challenges
- Multiple subsystems share timing, GPIO, power, and radio resources.
- Noise and short circuits can change behavior beyond the source module.
- Partial hardware evidence can be mistaken for complete system validation.
- Approximate sensors require calibration and drift awareness.
- Later changes can invalidate earlier test assumptions.

## Lessons Learned
- Make one change at a time and record it in logs or commit history.
- Validate with the final power arrangement before evaluating radio reliability.
- Keep sensor frames and units explicit in code and documentation.
- Separate prototype functionality from safely demonstrated functionality.
- Preserve failed experiments because they prevent repeated mistakes.

## Future Improvement
- Add dedicated test artifacts for this subsystem.
- Automate the test and record repeatable measurements.
- Improve power, isolation, and observability before final integration.
- Validate at least one full hardware run with the final revision.
- Update this section with actual measured results after validation.

# 11.9 18. Laptop BLE Logger

Bleak discovery, notification handling, and command framing are implemented on macOS.

## Purpose
- Define the role of 18. laptop ble logger in MAPril.
- Separate successful behavior from unresolved hardware risk.
- Preserve implementation evidence for later student projects.
- Identify tests that should be repeated before the system is considered complete.

## Implementation
- The implementation is part of the ESP32, controller, host, or mechanical integration depending on the subsystem.
- Configuration values are kept near the relevant firmware module.
- The system favors observable state and diagnostics over hidden behavior.
- Failure modes are logged or reflected in the user interface where practical.
- The implementation was reviewed together with wiring and power constraints.

## Initial Testing
- Test each subsystem independently before combined motion or radio tests.
- Record serial output for each startup, reset, and failure state.
- Compare repeated runs instead of relying on one successful demonstration.
- Inspect values under no motion, low motion, and motor-load conditions.
- Mark evidence as verified, partially verified, or only software-implemented.

## Observed Result
- The project reached a functioning prototype stage for many modules.
- Some modules were software-correct but hardware-sensitive.
- Data collection and plotting demonstrated the end-to-end sensing pipeline.
- BLE and motor reliability depended on power quality and repeated validation.
- Semi-autonomous behavior remained experimental rather than production-grade.

## Challenges
- Multiple subsystems share timing, GPIO, power, and radio resources.
- Noise and short circuits can change behavior beyond the source module.
- Partial hardware evidence can be mistaken for complete system validation.
- Approximate sensors require calibration and drift awareness.
- Later changes can invalidate earlier test assumptions.

## Lessons Learned
- Make one change at a time and record it in logs or commit history.
- Validate with the final power arrangement before evaluating radio reliability.
- Keep sensor frames and units explicit in code and documentation.
- Separate prototype functionality from safely demonstrated functionality.
- Preserve failed experiments because they prevent repeated mistakes.

## Future Improvement
- Add dedicated test artifacts for this subsystem.
- Automate the test and record repeatable measurements.
- Improve power, isolation, and observability before final integration.
- Validate at least one full hardware run with the final revision.
- Update this section with actual measured results after validation.

# 11.10 19. Controller Hardware Architecture

The separate controller contains a joystick, display, BLE client, and controller IMU.

## Purpose
- Define the role of 19. controller hardware architecture in MAPril.
- Separate successful behavior from unresolved hardware risk.
- Preserve implementation evidence for later student projects.
- Identify tests that should be repeated before the system is considered complete.

## Implementation
- The implementation is part of the ESP32, controller, host, or mechanical integration depending on the subsystem.
- Configuration values are kept near the relevant firmware module.
- The system favors observable state and diagnostics over hidden behavior.
- Failure modes are logged or reflected in the user interface where practical.
- The implementation was reviewed together with wiring and power constraints.

## Initial Testing
- Test each subsystem independently before combined motion or radio tests.
- Record serial output for each startup, reset, and failure state.
- Compare repeated runs instead of relying on one successful demonstration.
- Inspect values under no motion, low motion, and motor-load conditions.
- Mark evidence as verified, partially verified, or only software-implemented.

## Observed Result
- The project reached a functioning prototype stage for many modules.
- Some modules were software-correct but hardware-sensitive.
- Data collection and plotting demonstrated the end-to-end sensing pipeline.
- BLE and motor reliability depended on power quality and repeated validation.
- Semi-autonomous behavior remained experimental rather than production-grade.

## Challenges
- Multiple subsystems share timing, GPIO, power, and radio resources.
- Noise and short circuits can change behavior beyond the source module.
- Partial hardware evidence can be mistaken for complete system validation.
- Approximate sensors require calibration and drift awareness.
- Later changes can invalidate earlier test assumptions.

## Lessons Learned
- Make one change at a time and record it in logs or commit history.
- Validate with the final power arrangement before evaluating radio reliability.
- Keep sensor frames and units explicit in code and documentation.
- Separate prototype functionality from safely demonstrated functionality.
- Preserve failed experiments because they prevent repeated mistakes.

## Future Improvement
- Add dedicated test artifacts for this subsystem.
- Automate the test and record repeatable measurements.
- Improve power, isolation, and observability before final integration.
- Validate at least one full hardware run with the final revision.
- Update this section with actual measured results after validation.

# 11.11 20. Controller Display and App System

ST7789 rendering and app-screen state form the AMOS RM interface.

## Purpose
- Define the role of 20. controller display and app system in MAPril.
- Separate successful behavior from unresolved hardware risk.
- Preserve implementation evidence for later student projects.
- Identify tests that should be repeated before the system is considered complete.

## Implementation
- The implementation is part of the ESP32, controller, host, or mechanical integration depending on the subsystem.
- Configuration values are kept near the relevant firmware module.
- The system favors observable state and diagnostics over hidden behavior.
- Failure modes are logged or reflected in the user interface where practical.
- The implementation was reviewed together with wiring and power constraints.

## Initial Testing
- Test each subsystem independently before combined motion or radio tests.
- Record serial output for each startup, reset, and failure state.
- Compare repeated runs instead of relying on one successful demonstration.
- Inspect values under no motion, low motion, and motor-load conditions.
- Mark evidence as verified, partially verified, or only software-implemented.

## Observed Result
- The project reached a functioning prototype stage for many modules.
- Some modules were software-correct but hardware-sensitive.
- Data collection and plotting demonstrated the end-to-end sensing pipeline.
- BLE and motor reliability depended on power quality and repeated validation.
- Semi-autonomous behavior remained experimental rather than production-grade.

## Challenges
- Multiple subsystems share timing, GPIO, power, and radio resources.
- Noise and short circuits can change behavior beyond the source module.
- Partial hardware evidence can be mistaken for complete system validation.
- Approximate sensors require calibration and drift awareness.
- Later changes can invalidate earlier test assumptions.

## Lessons Learned
- Make one change at a time and record it in logs or commit history.
- Validate with the final power arrangement before evaluating radio reliability.
- Keep sensor frames and units explicit in code and documentation.
- Separate prototype functionality from safely demonstrated functionality.
- Preserve failed experiments because they prevent repeated mistakes.

## Future Improvement
- Add dedicated test artifacts for this subsystem.
- Automate the test and record repeatable measurements.
- Improve power, isolation, and observability before final integration.
- Validate at least one full hardware run with the final revision.
- Update this section with actual measured results after validation.

# 11.12 21. Joystick Calibration and Mapping

The controller calibrates its center and maps physical stick input into wheel commands.

## Purpose
- Define the role of 21. joystick calibration and mapping in MAPril.
- Separate successful behavior from unresolved hardware risk.
- Preserve implementation evidence for later student projects.
- Identify tests that should be repeated before the system is considered complete.

## Implementation
- The implementation is part of the ESP32, controller, host, or mechanical integration depending on the subsystem.
- Configuration values are kept near the relevant firmware module.
- The system favors observable state and diagnostics over hidden behavior.
- Failure modes are logged or reflected in the user interface where practical.
- The implementation was reviewed together with wiring and power constraints.

## Initial Testing
- Test each subsystem independently before combined motion or radio tests.
- Record serial output for each startup, reset, and failure state.
- Compare repeated runs instead of relying on one successful demonstration.
- Inspect values under no motion, low motion, and motor-load conditions.
- Mark evidence as verified, partially verified, or only software-implemented.

## Observed Result
- The project reached a functioning prototype stage for many modules.
- Some modules were software-correct but hardware-sensitive.
- Data collection and plotting demonstrated the end-to-end sensing pipeline.
- BLE and motor reliability depended on power quality and repeated validation.
- Semi-autonomous behavior remained experimental rather than production-grade.

## Challenges
- Multiple subsystems share timing, GPIO, power, and radio resources.
- Noise and short circuits can change behavior beyond the source module.
- Partial hardware evidence can be mistaken for complete system validation.
- Approximate sensors require calibration and drift awareness.
- Later changes can invalidate earlier test assumptions.

## Lessons Learned
- Make one change at a time and record it in logs or commit history.
- Validate with the final power arrangement before evaluating radio reliability.
- Keep sensor frames and units explicit in code and documentation.
- Separate prototype functionality from safely demonstrated functionality.
- Preserve failed experiments because they prevent repeated mistakes.

## Future Improvement
- Add dedicated test artifacts for this subsystem.
- Automate the test and record repeatable measurements.
- Improve power, isolation, and observability before final integration.
- Validate at least one full hardware run with the final revision.
- Update this section with actual measured results after validation.

# 11.13 22. Brightness and Saturation Controls

The settings app controls backlight and an RGB565 saturation transform.

## Purpose
- Define the role of 22. brightness and saturation controls in MAPril.
- Separate successful behavior from unresolved hardware risk.
- Preserve implementation evidence for later student projects.
- Identify tests that should be repeated before the system is considered complete.

## Implementation
- The implementation is part of the ESP32, controller, host, or mechanical integration depending on the subsystem.
- Configuration values are kept near the relevant firmware module.
- The system favors observable state and diagnostics over hidden behavior.
- Failure modes are logged or reflected in the user interface where practical.
- The implementation was reviewed together with wiring and power constraints.

## Initial Testing
- Test each subsystem independently before combined motion or radio tests.
- Record serial output for each startup, reset, and failure state.
- Compare repeated runs instead of relying on one successful demonstration.
- Inspect values under no motion, low motion, and motor-load conditions.
- Mark evidence as verified, partially verified, or only software-implemented.

## Observed Result
- The project reached a functioning prototype stage for many modules.
- Some modules were software-correct but hardware-sensitive.
- Data collection and plotting demonstrated the end-to-end sensing pipeline.
- BLE and motor reliability depended on power quality and repeated validation.
- Semi-autonomous behavior remained experimental rather than production-grade.

## Challenges
- Multiple subsystems share timing, GPIO, power, and radio resources.
- Noise and short circuits can change behavior beyond the source module.
- Partial hardware evidence can be mistaken for complete system validation.
- Approximate sensors require calibration and drift awareness.
- Later changes can invalidate earlier test assumptions.

## Lessons Learned
- Make one change at a time and record it in logs or commit history.
- Validate with the final power arrangement before evaluating radio reliability.
- Keep sensor frames and units explicit in code and documentation.
- Separate prototype functionality from safely demonstrated functionality.
- Preserve failed experiments because they prevent repeated mistakes.

## Future Improvement
- Add dedicated test artifacts for this subsystem.
- Automate the test and record repeatable measurements.
- Improve power, isolation, and observability before final integration.
- Validate at least one full hardware run with the final revision.
- Update this section with actual measured results after validation.

# 11.14 23. Language and Localization

English, Spanish, and Kiswahili labels are routed through shared UI text keys.

## Purpose
- Define the role of 23. language and localization in MAPril.
- Separate successful behavior from unresolved hardware risk.
- Preserve implementation evidence for later student projects.
- Identify tests that should be repeated before the system is considered complete.

## Implementation
- The implementation is part of the ESP32, controller, host, or mechanical integration depending on the subsystem.
- Configuration values are kept near the relevant firmware module.
- The system favors observable state and diagnostics over hidden behavior.
- Failure modes are logged or reflected in the user interface where practical.
- The implementation was reviewed together with wiring and power constraints.

## Initial Testing
- Test each subsystem independently before combined motion or radio tests.
- Record serial output for each startup, reset, and failure state.
- Compare repeated runs instead of relying on one successful demonstration.
- Inspect values under no motion, low motion, and motor-load conditions.
- Mark evidence as verified, partially verified, or only software-implemented.

## Observed Result
- The project reached a functioning prototype stage for many modules.
- Some modules were software-correct but hardware-sensitive.
- Data collection and plotting demonstrated the end-to-end sensing pipeline.
- BLE and motor reliability depended on power quality and repeated validation.
- Semi-autonomous behavior remained experimental rather than production-grade.

## Challenges
- Multiple subsystems share timing, GPIO, power, and radio resources.
- Noise and short circuits can change behavior beyond the source module.
- Partial hardware evidence can be mistaken for complete system validation.
- Approximate sensors require calibration and drift awareness.
- Later changes can invalidate earlier test assumptions.

## Lessons Learned
- Make one change at a time and record it in logs or commit history.
- Validate with the final power arrangement before evaluating radio reliability.
- Keep sensor frames and units explicit in code and documentation.
- Separate prototype functionality from safely demonstrated functionality.
- Preserve failed experiments because they prevent repeated mistakes.

## Future Improvement
- Add dedicated test artifacts for this subsystem.
- Automate the test and record repeatable measurements.
- Improve power, isolation, and observability before final integration.
- Validate at least one full hardware run with the final revision.
- Update this section with actual measured results after validation.

# 11.15 24. Controller Orientation and Locking

Accelerometer orientation uses threshold candidates and a lock setting.

## Purpose
- Define the role of 24. controller orientation and locking in MAPril.
- Separate successful behavior from unresolved hardware risk.
- Preserve implementation evidence for later student projects.
- Identify tests that should be repeated before the system is considered complete.

## Implementation
- The implementation is part of the ESP32, controller, host, or mechanical integration depending on the subsystem.
- Configuration values are kept near the relevant firmware module.
- The system favors observable state and diagnostics over hidden behavior.
- Failure modes are logged or reflected in the user interface where practical.
- The implementation was reviewed together with wiring and power constraints.

## Initial Testing
- Test each subsystem independently before combined motion or radio tests.
- Record serial output for each startup, reset, and failure state.
- Compare repeated runs instead of relying on one successful demonstration.
- Inspect values under no motion, low motion, and motor-load conditions.
- Mark evidence as verified, partially verified, or only software-implemented.

## Observed Result
- The project reached a functioning prototype stage for many modules.
- Some modules were software-correct but hardware-sensitive.
- Data collection and plotting demonstrated the end-to-end sensing pipeline.
- BLE and motor reliability depended on power quality and repeated validation.
- Semi-autonomous behavior remained experimental rather than production-grade.

## Challenges
- Multiple subsystems share timing, GPIO, power, and radio resources.
- Noise and short circuits can change behavior beyond the source module.
- Partial hardware evidence can be mistaken for complete system validation.
- Approximate sensors require calibration and drift awareness.
- Later changes can invalidate earlier test assumptions.

## Lessons Learned
- Make one change at a time and record it in logs or commit history.
- Validate with the final power arrangement before evaluating radio reliability.
- Keep sensor frames and units explicit in code and documentation.
- Separate prototype functionality from safely demonstrated functionality.
