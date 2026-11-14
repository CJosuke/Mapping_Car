#include "movement.h"

#include <math.h>

namespace movement
{
    namespace
    {
        DrivePins activePins{};
        bool initialized = false;
        int8_t leftTrimPercent = 0;
        int8_t rightTrimPercent = 0;

        constexpr uint8_t CH_RIGHT_IN1 = 0;
        constexpr uint8_t CH_RIGHT_IN2 = 1;
        constexpr uint8_t CH_LEFT_IN1 = 2;
        constexpr uint8_t CH_LEFT_IN2 = 3;

        uint8_t pwmBits = 8;

        uint8_t clampDuty(uint8_t duty)
        {
            const uint16_t maxDuty = (1U << pwmBits) - 1U;
            return (duty > maxDuty) ? static_cast<uint8_t>(maxDuty) : duty;
        }

        uint8_t clampDutyFromSigned(int16_t duty)
        {
            const int32_t absolute = (duty < 0) ? -duty : duty;
            const int32_t clamped = (absolute > 255) ? 255 : absolute;
            return static_cast<uint8_t>(clamped);
        }

        float clampMagnitude(float magnitude)
        {
            if (magnitude < 0.0f)
            {
                return 0.0f;
            }
            if (magnitude > 1.0f)
            {
                return 1.0f;
            }
            return magnitude;
        }

        float normalizeAngleDegrees(float angleDegrees)
        {
            float normalized = angleDegrees;
            while (normalized < 0.0f)
            {
                normalized += 360.0f;
            }
            while (normalized >= 360.0f)
            {
                normalized -= 360.0f;
            }
            return normalized;
        }

        uint8_t applyTrim(uint8_t baseDuty, int8_t trimPercent)
        {
            if (trimPercent == 0)
            {
                return baseDuty;
            }

            const int32_t adjusted = static_cast<int32_t>(baseDuty) * (100 + trimPercent) / 100;
            const int32_t clamped = (adjusted < 0) ? 0 : (adjusted > 255) ? 255
                                                                          : adjusted;
            return static_cast<uint8_t>(clamped);
        }

        void applyWheel(WheelDirection direction, uint8_t channelA, uint8_t channelB, uint8_t duty)
        {
            switch (direction)
            {
            case WheelDirection::FORWARD:
                ledcWriteChannel(channelA, duty);
                ledcWriteChannel(channelB, 0);
                break;
            case WheelDirection::REVERSE:
                ledcWriteChannel(channelA, 0);
                ledcWriteChannel(channelB, duty);
                break;
            case WheelDirection::STOP:
            default:
                ledcWriteChannel(channelA, 0);
                ledcWriteChannel(channelB, 0);
                break;
            }
        }
    } // namespace

    void begin(const DrivePins &pins, uint32_t pwmFreq, uint8_t bits)
    {
        activePins = pins;
        pwmBits = bits;

        pinMode(activePins.rightIn1, OUTPUT);
        pinMode(activePins.rightIn2, OUTPUT);
        pinMode(activePins.leftIn1, OUTPUT);
        pinMode(activePins.leftIn2, OUTPUT);

        ledcAttachChannel(activePins.rightIn1, pwmFreq, pwmBits, CH_RIGHT_IN1);
        ledcAttachChannel(activePins.rightIn2, pwmFreq, pwmBits, CH_RIGHT_IN2);
        ledcAttachChannel(activePins.leftIn1, pwmFreq, pwmBits, CH_LEFT_IN1);
        ledcAttachChannel(activePins.leftIn2, pwmFreq, pwmBits, CH_LEFT_IN2);

        initialized = true;
        stop();
    }

    void setDriveTrim(int8_t leftTrimPercentValue, int8_t rightTrimPercentValue)
    {
        leftTrimPercent = leftTrimPercentValue;
        rightTrimPercent = rightTrimPercentValue;
    }

    void clearDriveTrim()
    {
        leftTrimPercent = 0;
        rightTrimPercent = 0;
    }

    void moveBasic(WheelDirection leftWheel, WheelDirection rightWheel, uint8_t power)
    {
        if (!initialized)
        {
            return;
        }

        const uint8_t duty = clampDuty(power);
        const uint8_t leftDuty = applyTrim(duty, leftTrimPercent);
        const uint8_t rightDuty = applyTrim(duty, rightTrimPercent);

        applyWheel(rightWheel, CH_RIGHT_IN1, CH_RIGHT_IN2, rightDuty);
        applyWheel(leftWheel, CH_LEFT_IN1, CH_LEFT_IN2, leftDuty);
    }

    void moveDifferential(int16_t leftPower, int16_t rightPower)
    {
        if (!initialized)
        {
            return;
        }

        const uint8_t leftDuty = applyTrim(clampDutyFromSigned(leftPower), leftTrimPercent);
        const uint8_t rightDuty = applyTrim(clampDutyFromSigned(rightPower), rightTrimPercent);

        applyWheel(leftPower >= 0 ? WheelDirection::FORWARD : WheelDirection::REVERSE,
                   CH_LEFT_IN1, CH_LEFT_IN2, leftDuty);
        applyWheel(rightPower >= 0 ? WheelDirection::FORWARD : WheelDirection::REVERSE,
                   CH_RIGHT_IN1, CH_RIGHT_IN2, rightDuty);
    }

    WheelPower calculateWheelPowersForAngle(float angleDegrees, float magnitude, uint8_t maxPower)
    {
        const float normalizedMagnitude = clampMagnitude(magnitude);
        const float normalizedAngle = normalizeAngleDegrees(angleDegrees);
        const float angleRadians = normalizedAngle * static_cast<float>(M_PI) / 180.0f;

        const float xComponent = cosf(angleRadians);
        const float yComponent = sinf(angleRadians);

        const float leftScalar = (yComponent + xComponent) * normalizedMagnitude;
        const float rightScalar = (yComponent - xComponent) * normalizedMagnitude;

        const int16_t leftPower = static_cast<int16_t>(leftScalar * maxPower);
        const int16_t rightPower = static_cast<int16_t>(rightScalar * maxPower);

        return {leftPower, rightPower};
    }

    void moveByAngle(float angleDegrees, float magnitude, uint8_t maxPower)
    {
        const WheelPower power = calculateWheelPowersForAngle(angleDegrees, magnitude, maxPower);
        moveDifferential(power.leftPower, power.rightPower);
    }

    void stop()
    {
        if (!initialized)
        {
            return;
        }

        ledcWriteChannel(CH_RIGHT_IN1, 0);
        ledcWriteChannel(CH_RIGHT_IN2, 0);
        ledcWriteChannel(CH_LEFT_IN1, 0);
        ledcWriteChannel(CH_LEFT_IN2, 0);
    }
} // namespace movement
