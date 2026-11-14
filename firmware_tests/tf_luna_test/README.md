# tf_luna_test

Standalone TF-Luna range sensor test project.

## Contents

- `platformio.ini` — PlatformIO project setup
- `src/main.cpp` — UART lidar readout and validation code

## Purpose

This project isolates the TF-Luna sensor so range readings can be validated independently from the drive system, stepper, and IMU.
