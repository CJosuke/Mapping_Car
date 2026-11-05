#include "movement.h"

namespace movement
{
    namespace
    {
        DrivePins activePins{};
        bool initialized = false;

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

    void moveBasic(WheelDirection leftWheel, WheelDirection rightWheel, uint8_t power)
    {
        if (!initialized)
        {
            return;
        }

        const uint8_t duty = clampDuty(power);
        applyWheel(rightWheel, CH_RIGHT_IN1, CH_RIGHT_IN2, duty);
        applyWheel(leftWheel, CH_LEFT_IN1, CH_LEFT_IN2, duty);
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
