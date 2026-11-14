# MAPril Hardware Wiring

This document is the current source of truth for the robot hardware wiring. The ESP32 GPIO numbers are the authoritative mapping; they are the values used by the firmware in this project.

The purpose of this file is to match each real GPIO pin to the physical hardware device it is connected to.

## 1. Power and common ground

- 3.3V rail -> ESP32 3V3 and IMU logic rail
- GND -> ESP32 GND, IMU GND, speaker return, and shared low-side ground for electronics
- Motor supply -> H-bridge motor power input
- Motor ground -> shared ground with ESP32 and logic rail

Important: the motor power supply should not be connected directly to the ESP32 logic rails. The motor supply and logic ground must share a common ground, but the motor power should be kept separate from the 3.3V supply.

## 2. Drive motors

These are connected directly to the ESP32 GPIO outputs and are driven by the H-bridge.

| GPIO    | Device      | Connection      |
| ------- | ----------- | --------------- |
| GPIO 26 | Right motor | Right motor IN1 |
| GPIO 27 | Right motor | Right motor IN2 |
| GPIO 32 | Left motor  | Left motor IN1  |
| GPIO 14 | Left motor  | Left motor IN2  |

These four pins are the wheel drive control lines used by the robot motion code.

## 3. IMU

The IMU is connected over I2C.

| GPIO    | Device  | Connection |
| ------- | ------- | ---------- |
| GPIO 21 | MPU6050 | SDA        |
| GPIO 22 | MPU6050 | SCL        |
| 3.3V    | MPU6050 | VCC        |
| GND     | MPU6050 | GND        |

The firmware initializes the IMU using `Wire.begin()` with the ESP32 default I2C bus and reads the sensor at address `0x68`.

## 4. Speaker

| GPIO    | Device  | Connection             |
| ------- | ------- | ---------------------- |
| GPIO 25 | Speaker | signal / positive lead |
| GND     | Speaker | return / negative lead |

Use a transistor or driver stage if the speaker load is larger than a small buzzer-style piezo or if the current draw is not safe for direct GPIO drive.

## 5. TF-Luna lidar

The lidar is wired as a UART sensor.

| GPIO                 | Device  | Connection                        |
| -------------------- | ------- | --------------------------------- |
| GPIO 16              | TF-Luna | RX (connected to ESP32 TX line)   |
| GPIO 17              | TF-Luna | TX (connected to ESP32 RX line)   |
| 5V / 3.3V per module | TF-Luna | power, depending on module rating |
| GND                  | TF-Luna | ground                            |

The current project uses UART2 and a 115200 baud connection.

## 6. Lidar scan motor (stepper)

The scan/mast motor is currently configured as a 4-wire stepper and is wired independently from the wheel motors.

| GPIO    | Device          | Connection    |
| ------- | --------------- | ------------- |
| GPIO 18 | Stepper phase A | coil A        |
| GPIO 19 | Stepper phase B | coil B        |
| GPIO 23 | Stepper phase C | coil C        |
| GPIO 4  | Stepper phase D | coil D        |
| GND     | Stepper driver  | common ground |

This is the current provisional mapping used by the scan motor code. It is treated as a separate hardware block rather than a PCB net alias list.

## 7. Full current GPIO map

| GPIO    | Hardware device |
| ------- | --------------- |
| GPIO 26 | Right motor IN1 |
| GPIO 27 | Right motor IN2 |
| GPIO 32 | Left motor IN1  |
| GPIO 14 | Left motor IN2  |
| GPIO 25 | Speaker         |
| GPIO 21 | IMU SDA         |
| GPIO 22 | IMU SCL         |
| GPIO 16 | TF-Luna RX      |
| GPIO 17 | TF-Luna TX      |
| GPIO 18 | Lidar stepper A |
| GPIO 19 | Lidar stepper B |
| GPIO 23 | Lidar stepper C |
| GPIO 4  | Lidar stepper D |

## 8. Wiring notes

- The ESP32 GPIO numbers are the source of truth.
- PCB net names such as A3, A16, Z3, etc. are not the authoritative wiring reference for the software.
- The robot should have one shared ground between the ESP32 electronics and the motor power stage.
- The motor supply should be capable of the required current and should be protected against short conditions.
- Lidar and stepper wiring should be verified on the bench before full motion tests.

This document should be treated as the practical hardware map for assembly, debugging, and validation.
