#include "lidar_scan_motor.h"

namespace lidar_scan_motor
{
    namespace
    {
        ScanMotorPins activePins{};
        bool initialized = false;
        bool running = false;
        int8_t currentDirection = 1;
        uint32_t stepDelayMs = 6;
        uint32_t lastStepMs = 0;
        uint8_t stepIndex = 0;
        long absoluteStepCount = 0;
        long zeroStepCount = 0;
        bool sweepMode = false;
        int8_t sweepDirection = 1;
        long sweepTargetSteps = 0;

        // This stepper uses an 8-step half-step sequence, which requires 4096 steps
        // for one full revolution. Using 2048 makes the motor stop near 180°.
        constexpr long SWEEP_STEPS_PER_360 = 4096L;

        const uint8_t stepSequence[8][4] = {
            {1, 0, 0, 0},
            {1, 1, 0, 0},
            {0, 1, 0, 0},
            {0, 1, 1, 0},
            {0, 0, 1, 0},
            {0, 0, 1, 1},
            {0, 0, 0, 1},
            {1, 0, 0, 1}};

        uint32_t applySpeedMultiplier(uint32_t delayMs)
        {
            const uint32_t minimumDelayMs = 6U;
            return (delayMs < minimumDelayMs) ? minimumDelayMs : delayMs;
        }

        void writeStep(uint8_t index)
        {
            const uint8_t *pattern = stepSequence[index % 8];
            digitalWrite(activePins.phaseA, pattern[0] ? HIGH : LOW);
            digitalWrite(activePins.phaseB, pattern[1] ? HIGH : LOW);
            digitalWrite(activePins.phaseC, pattern[2] ? HIGH : LOW);
            digitalWrite(activePins.phaseD, pattern[3] ? HIGH : LOW);
        }
    } // namespace

    void begin(const ScanMotorPins &pins, uint32_t delayMs)
    {
        activePins = pins;
        stepDelayMs = applySpeedMultiplier(delayMs);

        pinMode(activePins.phaseA, OUTPUT);
        pinMode(activePins.phaseB, OUTPUT);
        pinMode(activePins.phaseC, OUTPUT);
        pinMode(activePins.phaseD, OUTPUT);

        initialized = true;
        absoluteStepCount = 0;
        zeroStepCount = 0;
        sweepMode = false;
        running = false;
        stepIndex = 0;
        stop();
    }

    void resetZero()
    {
        if (!initialized)
        {
            return;
        }
        zeroStepCount = absoluteStepCount;
    }

    long getRelativeStepCount()
    {
        if (!initialized)
        {
            return 0;
        }
        return absoluteStepCount - zeroStepCount;
    }

    bool isRunning()
    {
        return initialized && running;
    }

    void moveMotor(int8_t direction)
    {
        if (!initialized)
        {
            return;
        }

        if (direction == 0)
        {
            stop();
            return;
        }

        sweepMode = false;
        currentDirection = direction > 0 ? 1 : -1;
        stepDelayMs = 6U;
        running = true;
        lastStepMs = millis();
    }

    void startSweep360(int8_t direction)
    {
        if (!initialized)
        {
            return;
        }

        stepDelayMs = 6U;
        stepIndex = 0;
        absoluteStepCount = 0;
        zeroStepCount = 0;
        resetZero();
        sweepMode = true;
        sweepDirection = (direction >= 0) ? 1 : -1;
        sweepTargetSteps = SWEEP_STEPS_PER_360;
        currentDirection = sweepDirection;
        running = true;
        writeStep(stepIndex);
        lastStepMs = millis();
    }

    void update()
    {
        if (!initialized || !running)
        {
            return;
        }

        if ((millis() - lastStepMs) < stepDelayMs)
        {
            return;
        }

        lastStepMs = millis();

        if (sweepMode)
        {
            if (sweepDirection > 0)
            {
                ++absoluteStepCount;
                stepIndex = (stepIndex + 1U) % 8U;
                if (getRelativeStepCount() >= sweepTargetSteps)
                {
                    stop();
                    return;
                }
            }
            else
            {
                --absoluteStepCount;
                stepIndex = (stepIndex + 7U) % 8U;
                if (getRelativeStepCount() <= -sweepTargetSteps)
                {
                    stop();
                    return;
                }
            }

            writeStep(stepIndex);
            return;
        }

        if (currentDirection > 0)
        {
            ++absoluteStepCount;
            stepIndex = (stepIndex + 1U) % 8U;
        }
        else
        {
            --absoluteStepCount;
            stepIndex = (stepIndex + 7U) % 8U;
        }

        writeStep(stepIndex);
    }

    void stop()
    {
        if (!initialized)
        {
            return;
        }

        running = false;
        sweepMode = false;
        stepIndex = 0;
        lastStepMs = millis();
        digitalWrite(activePins.phaseA, LOW);
        digitalWrite(activePins.phaseB, LOW);
        digitalWrite(activePins.phaseC, LOW);
        digitalWrite(activePins.phaseD, LOW);
    }
} // namespace lidar_scan_motor
