# tf_luna_motor_imu_test

Combined validation project for the lidar sensor, stepper motor, and IMU.

## Contents

- `platformio.ini` — PlatformIO project setup
- `src/main.cpp` — combined scan and heading validation logic

## Purpose

This project is used to verify that the lidar motion and the IMU heading data are working together in the same runtime before relying on the integrated map logic.
