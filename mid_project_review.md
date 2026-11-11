# MAPril Mid-Project Review

## Project update

Our robot project is progressing well as a real hardware + software integration effort. The core architecture is now in place: an ESP32-based differential-drive robot with an IMU, a TF-Luna lidar, a lidar scan motor, a speaker, and Bluetooth/serial control. We have built the main codebase around a clean modular structure, with separate subsystems for movement, mapping, controller parsing, audio feedback, and sensor reading. The biggest milestone so far is that the firmware compiles and links successfully in PlatformIO, and the project is organized around a working baseline that can be expanded into the final robot behavior.

The custom PCB mapping work has also been an important step in making the hardware layout clearer and more maintainable. We have documented the board-level GPIO aliases and matched them to the real ESP32 pins used by the software. This gives us a much better picture of the physical robot architecture and helps clarify what is on the controller board versus what is external to it. We are not just building software in isolation; we are tying it to a concrete physical wiring plan that can be reviewed and debugged.

At this point, the project is in the phase where the main challenge is moving from a compiled, working baseline to a fully bench-tested robot. The main hardware setback we have encountered was damaging the H-bridge during early integration testing, which forced us to rethink the power-routing and driver layout before continuing. One practical result of that is that we may need to create an alternate PCB or revised driver board so the motor system is more robust and less prone to destructive mistakes. In addition to that, we have already solved the ESP32 serial detection issue, so the project is not blocked by the original port-discovery problem anymore. The remaining work is now focused on hardware repair, board revision, and validating the actual sensor and motor behavior on the bench.

## High-level design and current state

The current system is designed around a two-wheel base controlled by an ESP32 development board. The motor control layer drives the left and right wheels through an H-bridge and uses software-defined commands for forward, reverse, turn, and stop behavior. The IMU provides motion and heading information so that lidar scans can be translated into a world frame, and the TF-Luna provides range data. The lidar sweep motor rotates the sensor to create a scan pattern, and the robot saves map points to SPIFFS so they can be reviewed later.

The project is using a command protocol that accepts single-character commands over both USB serial and Bluetooth serial. This is useful both for debugging and for final remote control. In effect, the robot can already interpret motion commands, change speed, trigger sound effects, start/stop mapping sessions, and send map data over Bluetooth. One of the strengths of the current system is that these control functions are already implemented at the software layer, which makes it much easier to validate the hardware as we bring it online.

## Electronic parts and connection approach

The current hardware plan includes the key components needed for the robot to function:

- ESP32 Dev Module as the main microcontroller
- H-bridge driver for the two wheel motors
- Two DC wheel motors
- MPU6050 IMU for orientation and motion data
- TF-Luna lidar sensor for distance sensing
- Lidar scan motor and driver circuitry
- Speaker for audio feedback
- Bluetooth/serial interface for external command control
- Custom PCB/controller board for motor and sensor routing

The electrical connections are generally organized as follows:

- 5V motor power goes to the H-bridge motor supply rail
- 3.3V logic rails power the ESP32 and the IMU
- Ground is shared between the ESP32, H-bridge, sensors, and motor supply
- ESP32 GPIO lines drive the motor inputs and speaker
- IMU uses I2C communication through SDA/SCL
- TF-Luna uses UART communication
- Bluetooth serial provides a wireless command channel

We chose these parts because they are directly aligned with the system requirement: a low-cost, self-contained robot that can sense the environment, move, and record a map. The IMU and lidar together give us the data needed to build a map, while the Bluetooth/serial input allows easy testing and remote-control operation during development.

## Software stack and current implementation

The project is using the PlatformIO toolchain with the Arduino framework. The software is broken into separate modules, which has been especially helpful as the project grows. The modules include:

- Movement driver and wheel control
- Speaker sound generation
- IMU initialization and motion tracking
- TF-Luna UART parsing
- Lidar scan motor control
- Mapping logic and local session storage
- Controller parsing and command interpretation
- Bluetooth serial support for wireless control

The software is already set up to compile, build, and produce a firmware image. We have confirmed the firmware builds successfully in PlatformIO. The earlier serial-access issue was resolved by narrowing the problem down to the board/programming path rather than the code itself, and we have since moved past that obstruction. The current challenge is now more concrete and more mechanical: the H-bridge was damaged during early motor testing, and that means the project must move toward a more durable driver layout and an alternate PCB revision before the full robot can be run reliably.

## Mechanical plan and current status

The mechanical design is still a first-pass prototype but is consistent with the intended robot architecture. The project is based on a two-wheel mobile base, with a lidar sensor mounted in a position that allows scanning around the robot. The lidar scan motor is intended to rotate the sensor to build a more complete map. The custom PCB acts as the control and signal routing layer, while the mechanical platform provides mounting for the motors, sensors, and electronics.

The current design is enough to support a working prototype, but the next mechanical step is to validate that the physical sensor mount, wheel spacing, and sensor orientation are all consistent with the expected mapping behavior. We do not need a fully polished final chassis yet; the goal is to get a reliable test platform working first, then iterate on mounting and enclosure details if needed.

## Progress toward the final deliverable

The project has already achieved several important milestones from the proposal stage:

- Robot architecture is defined and implemented in code
- Control system and command parser are in place
- Sensor modules are in place for IMU and TF-Luna
- Mapping logic exists and can record scan points
- Speaker and motion outputs are implemented
- Separate project files have been created to test individual hardware pieces
- Bluetooth/serial control is implemented in firmware
- Custom PCB wiring has been mapped and documented

We have also reached the point where the project includes all major subsystems in one design, so the remaining work is a matter of validating and integrating them rather than inventing new functionality. This is a strong mid-project position because the baseline robot exists and the next steps are targeted and practical.

## Physical components and status

Current status of the hardware pieces:

- In hand or already assembled: ESP32 board, motor driver, wheel motors, IMU, TF-Luna, speaker, custom PCB, lidar scan motor, wiring and prototyping materials
- Ordered or sourced: any remaining support components needed for stable bench testing and final mounting
- Tested separately: the code for individual subsystem modules has been built and validated in stand-alone firmware test projects for the IMU, speaker, H-bridge logic, TF-Luna, and combinations of TF-Luna + scan motor + IMU
- Integrated on prototype: the main robot logic is assembled, but final bench validation is still underway

This means the project is not stuck at the concept stage. We are in the integration stage, which is exactly where more hardware debugging is expected. The major remaining challenge is repairing the hardware interface and ensuring the motor driver board is more robust before the rest of the system is validated. The H-bridge failure showed that the motor power path was not yet safe enough for repeated testing, and that is now a priority for the next revision.

## Difficulties encountered and what help is needed

The main difficulty so far has been hardware validation rather than software logic. The codebase and subsystem modules compile cleanly, and the serial/ESP32 detection issue has been worked through. The real setback came when the H-bridge was shorted during early motor testing, which damaged the driver path and forced a redesign of the motor supply and control routing. That event exposed a problem with the original motor driver implementation: a lack of proper protection, insufficient current handling, and a board layout that was not robust enough for repeated bench testing.

Because of this, we are now planning an alternate PCB or revised driver layout to protect the motor stage and reduce the chance of another destructive failure. We also need feedback on how to make the motor-power design more resilient before re-testing the robot. The software is clear, but the next big hardware fix is making the power stage and driver board durable enough for the final system.

## Goals already achieved and next milestone

We have already achieved the core software framework and hardware planning for the robot. Our immediate next goal is simple and concrete: get the ESP32 to flash consistently and then bring up the robot on the bench one subsystem at a time. Once that works, we can validate motion, then IMU, then lidar, then the full mapping pipeline. After that, we can focus on refining the robot behavior and adding any final mechanical improvements.

## Block diagram

```mermaid
flowchart LR
    subgraph Power[Power system]
        Battery[Battery pack / DC source]
        Reg[5V regulator / buck converter]
        LogicReg[3.3V regulator]
    end

    Battery -->|Battery voltage| Reg
    Reg -->|5V motor rail| HBridge[H-Bridge driver]
    Reg -->|5V logic rail| ESP32[ESP32 microcontroller]
    LogicReg -->|3.3V logic| ESP32
    Battery -->|ground| GND[Common ground rail]
    GND --> ESP32
    GND --> HBridge
    GND --> IMU[MPU6050]
    GND --> Lidar[TF-Luna]
    GND --> Speaker[Speaker]

    ESP32 -->|GPIO PWM| HBridge
    HBridge -->|Left motor output| LeftMotor[Left wheel motor]
    HBridge -->|Right motor output| RightMotor[Right wheel motor]

    ESP32 -->|I2C SDA/SCL| IMU
    ESP32 -->|UART TX/RX| Lidar
    ESP32 -->|GPIO PWM / signal| Speaker

    ESP32 -->|BluetoothClassic SPP| BT[Phone / laptop / terminal]
    ESP32 -->|USB serial| USB[USB serial debug]
    ESP32 -->|SPIFFS storage| Storage[Map session files]

    ESP32 -->|control and data| LidarMotor[Lidar scan motor driver]
    LidarMotor -->|motor rotation| Lidar

    IMU -->|heading / motion data| ESP32
    Lidar -->|distance + signal data| ESP32
    BT -->|W / A / S / D / X / H / P / R| ESP32
```

## Summary of current status

The project is in a strong mid-project state: the architecture is defined, the software baseline is working, the sensor and control subsystems are in place, and the hardware layout is documented. The remaining work is mostly focused on bench validation, serial connection/debugging, and making sure each subsystem works in the real robot before the final integration pass. We are on track to have a functional prototype, and the next step is making the hardware and software agree reliably on the bench.

## Discussion points for the in-class meeting

We would like feedback on the following:

- Whether the current robot architecture is the right balance of complexity and feasibility for the remaining timeline
- Suggestions for the safest redesign of the motor driver / H-bridge stage after the shorting issue
- Whether the revised PCB concept is the right path forward for a more robust prototype
- Feedback on the PCB wiring documentation and whether it is sufficiently clear for assembly/testing
- Recommendations for validation order: motor driver repair, then IMU, then lidar, then full mapping
- Whether the current mapping and command structure is appropriate for near-term testing
- Whether there are any parts of the original project scope that should be simplified or narrowed to fit the remaining time
- Any skills or examples we should cover in remaining lectures or office hours

This review is meant to guide our in-person discussion and help us make sure the project is on track toward a working deliverable.
