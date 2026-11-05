# MAPril Wiring Draft

This is a working wiring draft based on the handwritten pin notes in the photo and the current code in the project. It is meant to be reviewed and corrected if any physical wiring differs from the board layout.

## Confirmed project pin assignments

### Drive motors and H-bridge
- Right motor IN1 -> GPIO 26
- Right motor IN2 -> GPIO 27
- Left motor IN1 -> GPIO 32
- Left motor IN2 -> GPIO 14

### Lidar scan motor
- Lidar scan motor IN1 -> GPIO 33
- Lidar scan motor IN2 -> GPIO 13

### TF-Luna lidar (UART)
- Lidar RX -> GPIO 16
- Lidar TX -> GPIO 17
- UART baud -> 115200

### Speaker
- Speaker signal -> GPIO 25
- Speaker ground -> common GND

### MPU6050 IMU (I2C)
- SDA -> GPIO 21
- SCL -> GPIO 22
- VCC -> 3.3V
- GND -> common GND

### Power / common connections
- 3.3V -> sensor and logic rail
- GND -> shared ground between ESP32, IMU, lidar, and H-bridge logic
- Motor power -> dedicated motor supply, not the ESP32 5V/3.3V rail

## Notes from the photo

The handwritten note appears to show the ESP32 pinout and a rough H-bridge / IMU / speaker layout. The sketch lines up with the current code for the major controls, especially:
- right motor on GPIO 26 / 27
- left motor on GPIO 32 / 14
- scan motor on GPIO 33 / 13
- speaker on GPIO 25
- lidar UART on GPIO 16 / 17

The only thing to double-check in the physical build is whether the IMU uses the standard ESP32 I2C pins, which are normally SDA=GPIO 21 and SCL=GPIO 22 on most ESP32 dev boards.

## Important safety note
- Use a proper motor driver power supply for the wheel motors.
- Share grounds between the ESP32 and the H-bridge, sensors, and motor driver logic.
- If the speaker is not a piezo buzzer, consider a transistor or small amplifier stage.

## Source references
- Firmware pin definitions: src/main.cpp
- Hardware overview: README.md

This file is a draft and should be treated as a starting point for a final hardware wiring checklist.
