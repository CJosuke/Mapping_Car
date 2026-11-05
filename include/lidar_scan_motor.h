#pragma once

#include <Arduino.h>

namespace lidar_scan_motor
{
    struct ScanMotorPins
    {
        uint8_t in1;
        uint8_t in2;
    };

    void begin(const ScanMotorPins &pins, uint32_t pwmFreq = 12000, uint8_t pwmBits = 8);

    // direction: -1 reverse, 0 stop, +1 forward
    void moveMotor(int8_t direction, uint8_t speed);
    void stop();
} // namespace lidar_scan_motor
