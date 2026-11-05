# MAPril Custom PCB Wiring Map

This document captures the board-level wiring for the custom PCB created for the MAPril robot. The goal is to keep the board net names and the actual ESP32 GPIO assignments separate so it is clear which labels belong to the PCB and which belong to the firmware.

## 1. Scope of this board

This PCB is the controller and driver board for the robot core functions:

- wheel motor control
- speaker output
- IMU interface
- board-level power routing
- MCU pin aliases for the custom layout

The lidar sensor and the lidar scan motor are not part of this PCB and are intentionally wired separately. Their GPIO assignments remain in the firmware, but they are not routed through this custom board.

## 2. Logic behind the mapping

The custom PCB is not a raw ESP32 breakout. It is a physical alias layer: the board assigns cleaner names like A3, A6, Z3, A16, and A17 to the ESP32 pins so the wiring is easier to follow on the PCB.

The firmware still uses the real GPIO numbers. The board labels only help a hardware builder understand where each signal lands physically on the PCB.

In short:

- firmware pin: GPIO 26
- PCB alias: A3
- actual function: right motor drive line

## 3. MCU pin alias map from the actual board drawing

These are the pin assignments written on the PCB sketch under the MCU section:

- GPIO 26 -> A3
- GPIO 27 -> A6
- GPIO 32 -> Z3
- GPIO 14 -> Z8
- GPIO 25 -> Z10
- GPIO 22 -> A16
- GPIO 21 -> A17
- 3.3V -> A1
- GND -> A10
- GND -> Z11
- VIN -> Z13

These are the core board aliases that define the custom PCB layout.

## 4. Firmware pin assignments used by the code

This is the actual ESP32 GPIO map currently used by the software in the project.

### 4.1 Drive motors

- Right motor IN1 -> GPIO 26
- Right motor IN2 -> GPIO 27
- Left motor IN1 -> GPIO 32
- Left motor IN2 -> GPIO 14

These four pins are the core motion outputs and are the ones most directly mapped to the board aliases above.

### 4.2 Speaker

- Speaker signal -> GPIO 25
- Speaker ground -> common GND

On the PCB, that reads as:

- GPIO 25 -> Z10
- speaker negative -> A11

### 4.3 IMU (I2C)

- SDA -> GPIO 21
- SCL -> GPIO 22
- VCC -> 3.3V
- GND -> common GND

On the PCB, this appears as:

- GPIO 21 -> A17
- GPIO 22 -> A16
- 3.3V -> A1
- IMU ground -> Z10

### 4.4 Power and common rails

- 3.3V -> A1
- GND -> A10 / Z11
- VIN -> Z13
- V+ -> 5V positive rail
- V- -> 5V ground rail

## 5. Board-level notes written on the PCB sketch

These notes describe the local naming used by the custom board itself.

### 5.1 Motor driver / H-bridge labels

From the board notes:

- RI -> right input
- RO -> right output
- LI -> left input
- LO -> left output

The board layout appears to map the H-bridge signals like this:

- 1 / 16 -> A1
- 2 -> A3
- 3 -> RI
- 6 -> RO
- 10 -> Z8
- 11 -> LO
- 12 -> A10
- 14 -> LI
- 15 -> Z3

Some of the smaller labels are difficult to read in the photo, so the values above should be treated as the current understood board net names rather than a guaranteed final netlist.

### 5.2 IMU mapping notes

From the board sketch:

- 1 -> A1
- 2 -> Z10
- 3 -> A16
- 4 -> A17

This matches the IMU wiring intended for:

- power
- ground
- SCL
- SDA

### 5.3 Speaker mapping notes

From the board sketch:

- Negative -> A11
- Positive -> Z10

This corresponds to the speaker signal and return path on the custom PCB.

## 6. External modules intentionally kept off this PCB

The following modules are not part of this custom PCB and should be treated as separate hardware blocks:

### 6.1 TF-Luna lidar

- Lidar RX -> GPIO 16
- Lidar TX -> GPIO 17
- UART -> 115200

These lines remain in the firmware but are separate from the custom board and are wired externally.

### 6.2 Lidar scan motor

- Lidar scan motor IN1 -> GPIO 33
- Lidar scan motor IN2 -> GPIO 13

This motor is also a separate external module, not included in the board-specific mapping above.

This distinction matters because the PCB is only the robot controller interface board. The lidar sensor and its scan motor are intentionally independent hardware pieces.

## 7. Interpretation summary

The clearest way to read the board is:

- GPIO 26 = A3
- GPIO 27 = A6
- GPIO 32 = Z3
- GPIO 14 = Z8
- GPIO 25 = Z10
- GPIO 22 = A16
- GPIO 21 = A17

Those board aliases correspond to the robot’s main functions:

- motor control
- speaker output
- IMU bus
- board-local routing

The lidar and lidar scan motor remain separate and should not be added to this custom PCB mapping sheet.

## 8. Unclear labels still marked for physical verification

The sketch still has a few labels that are hard to read, and they should remain marked as placeholders until verified on the real board:

- GPIO 0 -> ???
- GPIO 2 -> ???
- GPIO 4 -> ???
- GPIO 12 -> ???
- GPIO 13 -> ???
- GPIO 15 -> ???
- GPIO 16 -> ???
- GPIO 17 -> ???

These are not the active robot mapping pins for the current board design and should not be treated as part of the final PCB logic until confirmed.

## 9. Safety notes

- Use a proper motor supply for the wheel motors; do not power them from the ESP32 logic rail.
- Keep grounds common between the ESP32, H-bridge, IMU, and external modules.
- If the speaker is not a piezo buzzer, use a transistor or amplifier stage.
- Treat all board labels as PCB-local aliases unless they are confirmed against the real hardware.

## 10. Source references

- Firmware pin definitions: src/main.cpp
- Hardware overview: README.md
- Uploaded PCB sketch: board photo in the workspace

This is the current working board map based on the final information added to the photo and the code’s actual runtime pin assignments.
