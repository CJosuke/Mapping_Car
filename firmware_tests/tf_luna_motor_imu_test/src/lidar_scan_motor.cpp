#include "lidar_scan_motor.h"

namespace lidar_scan_motor
{
    namespace
    {
        ScanMotorPins activePins{};
        bool initialized = false;
        uint8_t pwmBits = 8;

        constexpr uint8_t CH_SCAN_IN1 = 4;
        constexpr uint8_t CH_SCAN_IN2 = 5;

        uint8_t clampDuty(uint8_t duty)
        {
            const uint16_t maxDuty = (1U << pwmBits) - 1U;
            return (duty > maxDuty) ? static_cast<uint8_t>(maxDuty) : duty;
        }
    } // namespace

    void begin(const ScanMotorPins &pins, uint32_t pwmFreq, uint8_t bits)
    {
        activePins = pins;
        pwmBits = bits;

        pinMode(activePins.in1, OUTPUT);
        pinMode(activePins.in2, OUTPUT);

        ledcAttachChannel(activePins.in1, pwmFreq, pwmBits, CH_SCAN_IN1);
        ledcAttachChannel(activePins.in2, pwmFreq, pwmBits, CH_SCAN_IN2);

        initialized = true;
        stop();
    }

    void moveMotor(int8_t direction, uint8_t speed)
    {
        if (!initialized)
        {
            return;
        }

        const uint8_t duty = clampDuty(speed);

        if (direction > 0)
        {
            ledcWriteChannel(CH_SCAN_IN1, duty);
            ledcWriteChannel(CH_SCAN_IN2, 0);
        }
        else if (direction < 0)
        {
            ledcWriteChannel(CH_SCAN_IN1, 0);
            ledcWriteChannel(CH_SCAN_IN2, duty);
        }
        else
        {
            stop();
        }
    }

    void stop()
    {
        if (!initialized)
        {
            return;
        }

        ledcWriteChannel(CH_SCAN_IN1, 0);
        ledcWriteChannel(CH_SCAN_IN2, 0);
    }
} // namespace lidar_scan_motor
