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

        // Soft-start state per wheel. target is the requested signed duty (-255..255, negative =
        // reverse); current is the duty actually on the pins, which climbs toward target at
        // kRampDutyPerMs (0 -> 170 in about 0.4 s) so the motors never see a full-power step.
        struct WheelRamp
        {
            float current = 0.0f;
            int16_t target = 0;
            int16_t written = 0;
        };

        constexpr float kRampDutyPerMs = 0.4f;
        WheelRamp leftRamp;
        WheelRamp rightRamp;
        uint32_t lastRampMicros = 0;

        void writeSigned(int16_t signedDuty, uint8_t channelA, uint8_t channelB)
        {
            const uint8_t magnitude = clampDutyFromSigned(signedDuty);
            if (signedDuty > 0)
            {
                ledcWriteChannel(channelA, magnitude);
                ledcWriteChannel(channelB, 0);
            }
            else if (signedDuty < 0)
            {
                ledcWriteChannel(channelA, 0);
                ledcWriteChannel(channelB, magnitude);
            }
            else
            {
                ledcWriteChannel(channelA, 0);
                ledcWriteChannel(channelB, 0);
            }
        }

        void stepRamp(WheelRamp &wheel, float dtMs)
        {
            const float target = static_cast<float>(wheel.target);
            if (wheel.target == 0)
            {
                wheel.current = 0.0f;
                return;
            }
            if (wheel.current != 0.0f && ((wheel.current > 0.0f) != (target > 0.0f)))
            {
                // Direction flip: drop to zero first, then ramp up the other way.
                wheel.current = 0.0f;
                return;
            }
            if (fabsf(target) <= fabsf(wheel.current))
            {
                wheel.current = target;
                return;
            }
            const float magnitude = fminf(fabsf(target), fabsf(wheel.current) + (kRampDutyPerMs * dtMs));
            wheel.current = (target > 0.0f) ? magnitude : -magnitude;
        }

        void setTargets(int16_t leftSigned, int16_t rightSigned)
        {
            // Restart the ramp clock only when coming from a full stop, so repeated calls with the
            // same target (autonomous mode calls every loop) do not keep resetting the elapsed time.
            if (leftRamp.target == 0 && rightRamp.target == 0)
            {
                lastRampMicros = micros();
            }
            leftRamp.target = leftSigned;
            rightRamp.target = rightSigned;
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

        setTargets(static_cast<int16_t>(static_cast<int>(leftWheel) * leftDuty),
                   static_cast<int16_t>(static_cast<int>(rightWheel) * rightDuty));
    }

    void moveDifferential(int16_t leftPower, int16_t rightPower)
    {
        if (!initialized)
        {
            return;
        }

        const uint8_t leftDuty = applyTrim(clampDutyFromSigned(leftPower), leftTrimPercent);
        const uint8_t rightDuty = applyTrim(clampDutyFromSigned(rightPower), rightTrimPercent);

        setTargets(static_cast<int16_t>((leftPower >= 0) ? leftDuty : -static_cast<int>(leftDuty)),
                   static_cast<int16_t>((rightPower >= 0) ? rightDuty : -static_cast<int>(rightDuty)));
    }

    void update()
    {
        if (!initialized)
        {
            return;
        }

        const uint32_t nowMicros = micros();
        float dtMs = static_cast<float>(nowMicros - lastRampMicros) / 1000.0f;
        lastRampMicros = nowMicros;
        if (dtMs > 50.0f)
        {
            dtMs = 50.0f; // after a long stall, do not jump the ramp
        }

        stepRamp(leftRamp, dtMs);
        stepRamp(rightRamp, dtMs);

        const int16_t leftNow = static_cast<int16_t>(lroundf(leftRamp.current));
        const int16_t rightNow = static_cast<int16_t>(lroundf(rightRamp.current));
        if (leftNow != leftRamp.written)
        {
            writeSigned(leftNow, CH_LEFT_IN1, CH_LEFT_IN2);
            leftRamp.written = leftNow;
        }
        if (rightNow != rightRamp.written)
        {
            writeSigned(rightNow, CH_RIGHT_IN1, CH_RIGHT_IN2);
            rightRamp.written = rightNow;
        }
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

        leftRamp = WheelRamp{};
        rightRamp = WheelRamp{};

        ledcWriteChannel(CH_RIGHT_IN1, 0);
        ledcWriteChannel(CH_RIGHT_IN2, 0);
        ledcWriteChannel(CH_LEFT_IN1, 0);
        ledcWriteChannel(CH_LEFT_IN2, 0);
    }
} // namespace movement
