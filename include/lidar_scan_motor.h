#pragma once

#include <Arduino.h>

namespace lidar_scan_motor
{
    struct ScanMotorPins
    {
        uint8_t phaseA;
        uint8_t phaseB;
        uint8_t phaseC;
        uint8_t phaseD;
    };

    void begin(const ScanMotorPins &pins, uint32_t stepDelayMs = 8);

    // direction: -1 reverse, 0 stop, +1 forward
    void moveMotor(int8_t direction);
    void startSweep360(int8_t direction = 1);
    void resetZero();
    long getRelativeStepCount();
    bool isRunning();
    void update();
    void stop();
} // namespace lidar_scan_motor
