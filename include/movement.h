#pragma once

#include <Arduino.h>

namespace movement
{
    enum class WheelDirection : int8_t
    {
        REVERSE = -1,
        STOP = 0,
        FORWARD = 1
    };

    struct DrivePins
    {
        uint8_t rightIn1;
        uint8_t rightIn2;
        uint8_t leftIn1;
        uint8_t leftIn2;
    };

    struct WheelPower
    {
        int16_t leftPower;
        int16_t rightPower;
    };

    void begin(const DrivePins &pins, uint32_t pwmFreq = 15000, uint8_t pwmBits = 8);

    void setDriveTrim(int8_t leftTrimPercent, int8_t rightTrimPercent);
    void clearDriveTrim();

    // Basic movement API requested: left wheel direction, right wheel direction, and power.
    void moveBasic(WheelDirection leftWheel, WheelDirection rightWheel, uint8_t power);

    // Generic differential-drive API for joystick or heading-based inputs.
    void moveDifferential(int16_t leftPower, int16_t rightPower);

    // Soft-start: moveBasic/moveDifferential set a target and update() raises the real PWM toward it
    // gradually. Call update() every loop pass. Power reductions, stop() and direction flips are
    // immediate; only increases are rate limited.
    void update();
    WheelPower calculateWheelPowersForAngle(float angleDegrees, float magnitude, uint8_t maxPower = 255);
    void moveByAngle(float angleDegrees, float magnitude, uint8_t maxPower = 255);

    void stop();
} // namespace movement
