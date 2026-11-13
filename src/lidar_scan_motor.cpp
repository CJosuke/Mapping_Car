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
        stop();
    }

    void moveMotor(int8_t direction, uint8_t speed)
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

        currentDirection = direction > 0 ? 1 : -1;
        running = true;

        if (speed > 0)
        {
            const uint32_t requestedDelay = 6U;
            stepDelayMs = applySpeedMultiplier(requestedDelay);
        }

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
        if (currentDirection > 0)
        {
            stepIndex = (stepIndex + 1U) % 8U;
        }
        else
        {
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
        digitalWrite(activePins.phaseA, LOW);
        digitalWrite(activePins.phaseB, LOW);
        digitalWrite(activePins.phaseC, LOW);
        digitalWrite(activePins.phaseD, LOW);
    }
} // namespace lidar_scan_motor
