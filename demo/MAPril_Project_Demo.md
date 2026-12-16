# MAPril — Demo Presentation Script

## Slide 1 — Title

**MAPril**

**Project member: Arthur Mahu**

MAPril is an ESP32 robot platform for sensing, differential movement, obstacle mapping, autonomous navigation experiments, BLE control, and a separate handheld controller.

Visual: the travel and obstacle maps below show successful sensor-data collection from a real robot run.

## Slide 2 — Motivation

MAPril addresses the problem of building an understandable, low-cost mobile mapping platform from multiple systems that are difficult to combine: motor control, ranging, heading estimation, steering, wireless communication, and software visualization.

Specific problems:

- A robot needs to know when motion is working and when it is stalled.
- A lidar rotation platform needs to associate distance readings with angle.
- An IMU estimate is needed to place those readings in the same frame.
- BLE data needs to reach a laptop or controller reliably.
- A student-built system needs to remain diagnosable when motors, sensors, radio, and power share one platform.

The educational goal is not to make a perfect commercial system; it is to integrate those subsystems and produce evidence of data collection, approximation, and debugging.

## Slide 3 — Implementation

### What was built

- An ESP32 differential-drive robot with four motor H-bridge inputs.
- A TF-Luna lidar connected over UART.
- A rotating 4-phase scan platform for the lidar.
- An MPU6050 IMU for heading and later tilt/orientation values.
- A speaker and command/sound system.
- A NimBLE Nordic-UART-style server on the robot.
- A macOS Bleak-based BLE logger and CSV capture pipeline.
- A separate ESP32 AMOS RM/ST7789 controller with joystick control.
- A semi-autonomous scan-and-heading controller.
- A visualizer that creates travel paths, obstacle maps, and distance distributions.

### How it works

1. The laptop or handheld controller sends motion, lidar, sound, mapping, and autonomous commands.
2. The ESP32 sends signed left/right wheel power to the H-bridge.
3. TF-Luna and the scan stepper produce range and angle samples.
4. MPU6050 heading/acceleration estimates provide orientation context.
5. The map builder combines heading, sweep angle, distance, and approximate travel position.
6. The laptop logger captures `MAP_BEGIN` through `MAP_END` sessions into CSV data.
7. Python plotting tools convert the capture into obstacle and travel visualizations.

### Unique solutions beyond tutorials

- Buffered partial BLE command lines instead of assuming notification boundaries are command boundaries.
- Added alternating lidar sweep direction and sweep-complete acknowledgments.
- Added soft-start wheel ramps and immediate zero/decels to reduce voltage and radio interruption.
- Added BLE disconnect reasons, RSSI reporting, and link summaries.
- Added map fallback behavior and RAM-backed capture when storage or timing failed.
- Separated robot, controller, and host implementations into different app modules.
- Added an app launcher, proportional differential joystick mixing, settings, translation support, and a Dino-style game.
- Used IMU heading plus lidar angle/distance to create obstacle coordinates rather than only displaying raw sensor readings.

## Slide 4 — Challenges and setbacks

### BLE migration

The project began with older Bluetooth-style serial assumptions and later migrated to BLE with NimBLE for the robot, controller, and laptop logger. Progress slowed because discovery, characteristic subscription, notification fragmentation, connection intervals, MTUs, reconnects, and the one-client BLE limit all had to be handled together.

### Motor power and ESP32 damage

The motors were a major source of electrical noise. Motor switching disturbed links and could contribute to resets or disconnects. The project also experienced shorting and damage to remaining ESP32 boards because early testing did not have a sufficiently controlled motor and logic power arrangement.

The identified hardware correction is:

- a separate or well-regulated logic supply;
- common ground with a deliberate motor-current return path;
- a bulk electrolytic capacitor, approximately 470–1000 µF, near the motor H-bridge supply;
- 100 nF ceramic capacitors across each motor;
- short, shielded motor wiring where practical;
- a supply capable of motor stall current without collapsing ESP32 logic power.

Software mitigation alone was not enough. Motor soft-start, lower controller power, and BLE logging improved diagnosis but did not replace correct power hardware.

### Handheld controller trial

The AMOS RM controller was built as a separate ESP32 prototype with BLE, a joystick, ST7789 display, and an MPU6050. It worked inconsistently during integrated tests:

- BLE discovery/reconnect could be unstable.
- ADC center calibration changed menu and motion behavior.
- Noise and voltage transients could disconnect it.
- The controller's current and controller-to-robot timing needed repeated hardware validation.
- UI, BLE, and motor state had to be coordinated to prevent unwanted movement.

The software controller is present and features a structured app system, but it remains a prototype that needs repeated end-to-end hardware testing.

### Approximate autonomous behavior

A semi-autonomous state machine was added. It performs a lidar sweep, records clearance sectors, chooses the strongest clear heading, turns, and can continue toward a target. It also supports obstacle stops and map dump flow.

It is demonstrably software-capable, but it is not yet a robust autonomous system:

- pose drift affects distance and route accuracy;
- wheel motion and heading are not encoder-closed-loop;
- vibration and sensor noise affect heading estimates;
- one 360-degree sweep is not enough to guarantee a safe route;
- the final hardware power issue limited sustained validation.

This section should be described honestly as an in-development semi-autonomous system, not a fully reliable autonomous robot.

## Slide 5 — Results and future work

### Evidence of successful data collection

MAPril was able to collect and export real sensing sessions:

- TF-Luna distances were measured.
- MPU6050 heading was sampled with the lidar angle.
- The sweep-step counter gave a useful lidar orientation model.
- Travel and stop state were associated with the measurements.
- Laptop capture reconstructed and stored CSV map sessions.
- Python plotting generated 2D obstacle, 3D obstacle, travel, and distance-histogram views.

The resulting position is approximate rather than exact. Using IMU heading, approximate travel motion, and lidar sweep angle, obstacle points could be transformed into a shared origin frame and displayed. That is enough to show recognizable location structure and obstacle trends, although pose drift causes distortion, especially over loops or direction reversals.

### Finished and demonstrated abilities

- Manual differential movement.
- Lidar sweep and distance collection.
- Session/stop-point map capture.
- Approximate obstacle/travel plotting.
- BLE laptop control and logging.
- Lidar and autonomous scan state logging.
- Controller UI navigation and app structure.
- One prototype run of semi-autonomous scan/avoidance behavior.

### Immediate future work

- Replace or supplement IMU pose estimates with wheel encoders and sensor fusion.
- Rebuild and test the motor power network with correct bulk/local capacitance.
- Validate BLE only after the power system is stable.
- Implement continuous live lidar streaming to the controller.
- Add live controller map occupancy display.
- Make semi-autonomous navigation closed-loop with safety margins and route verification.

### Demo conclusion

MAPril reached meaningful data collection and produced real mapped outputs. It also showed why the final autonomous and controller reliability milestones depend on electrical isolation, common ground, motion estimation, and repeated hardware validation—not just firmware.
