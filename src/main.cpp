#include <Arduino.h>
#include "ble_serial_server.h"
#include <Wire.h>
#include <esp_system.h>

#include "autonomous_driving/autonomous_driving.h"
#include "controller_logic.h"
#include "imu_mpu6050.h"
#include "lidar_scan_motor.h"
#include "lidar_tfluna.h"
#include "map.h"
#include "movement.h"
#include "speaker_sounds.h"

namespace
{
    constexpr char BT_DEVICE_NAME[] = "MAPril_Robot";

    constexpr uint8_t RIGHT_IN1 = 26;
    constexpr uint8_t RIGHT_IN2 = 27;
    constexpr uint8_t LEFT_IN1 = 32;
    constexpr uint8_t LEFT_IN2 = 14;

    constexpr uint8_t SPEAKER_PIN = 25;

    constexpr int8_t LIDAR_RX_PIN = 17;
    constexpr int8_t LIDAR_TX_PIN = 16;

    constexpr uint8_t LIDAR_STEP_A = 18;
    constexpr uint8_t LIDAR_STEP_B = 19;
    constexpr uint8_t LIDAR_STEP_C = 23;
    constexpr uint8_t LIDAR_STEP_D = 4;

    constexpr uint8_t SPEED_DUTY_1 = 140;
    constexpr uint8_t SPEED_DUTY_2 = 190;
    constexpr uint8_t SPEED_DUTY_3 = 240;

    BleSerialServer serialBt;
    ImuMpu6050 imu;
    TfLunaLidar lidar;
    robot_map::MapBuilder mapper;
    autonomous_driving::SelfDrivingController autonomousDriver;

    constexpr float kDefaultAutonomousTargetMeters = 5.0f;
    constexpr float kAutonomousClearanceCm = 30.0f;
    constexpr uint32_t kAutonomousDriveTimeoutSecondsPerMeter = 60U;

    uint8_t currentSpeedDuty = SPEED_DUTY_2;
    uint32_t lastTelemetryMs = 0;
    uint32_t lidarStepCounterUniversal = 0;
    uint32_t lidarStepCounterLocal = 0;
    uint32_t autonomousDriveStartedMs = 0;
    uint32_t autonomousDriveTimeoutMs = 0;
    uint32_t stopCommandStartedMs = 0;
    bool lidarStepperEnabled = false;
    bool telemetryStreamEnabled = false;
    bool autonomousDriveRunning = false;
    bool stopCommandActive = false;
    bool autonomousObstacleScanActive = false;
    bool autonomousInitialScanDone = false;
    bool nextLidarSweepClockwise = true;
    bool manualLidarSweepActive = false;

    // One 360 pass is binned into kScanBins sectors (bin kScanBins/2 is straight ahead).
    // Angles are robot-relative, counter-clockwise positive. Positive sweep steps are
    // assumed to be clockwise, matching nextLidarSweepClockwise.
    constexpr int kScanBins = 36;
    constexpr float kPi = 3.14159265f;
    constexpr float kTwoPi = 6.2831853f;
    constexpr long kSweepStepsPer360 = 4096L;
    constexpr uint16_t kMinViableClearanceCm = 60U;
    constexpr float kTurnToleranceRad = 0.14f;
    constexpr uint32_t kTurnTimeoutMs = 6000U;
    constexpr uint32_t kRescanHoldoffMs = 10000U;
    constexpr uint32_t kClearDriveConfirmMs = 300U;

    uint16_t scanBinMinCm[kScanBins] = {0};
    bool autonomousTurnActive = false;
    bool autonomousTurnPolaritySettled = false;
    bool autonomousRescanAllowed = true;
    bool resetReasonReported = false;

    // Stall detection: drive power starts low and ramps up while no motion is seen. If there is
    // still no motion at full power, the robot stops and sounds the warning tone.
    constexpr int16_t kRampStartPower = SPEED_DUTY_2;
    constexpr int16_t kRampMaxPower = 255;
    constexpr int16_t kRampStepPower = 8;
    constexpr uint32_t kRampStepMs = 250U;
    constexpr uint32_t kMotionLostMs = 2500U;
    constexpr uint32_t kFullPowerStallMs = 2000U;
    constexpr uint16_t kLidarMotionCm = 5U;
    constexpr uint32_t kProgressWindowMs = 1000U;
    // Below this the motors only creep or stall (manual speed 1 is the weakest level known to drive).
    constexpr int16_t kMinDrivePower = SPEED_DUTY_1;
    constexpr float kImuMotionRatio = 2.5f;
    constexpr float kImuMotionMarginG = 0.012f;

    float imuMotionScore = 0.0f;
    float imuNoiseBaseline = 0.004f;
    int16_t autonomousRampPower = kRampStartPower;
    bool autonomousDriveSegmentActive = false;
    bool autonomousMotionDetected = false;
    uint32_t autonomousRampLastStepMs = 0;
    uint32_t autonomousLastMotionMs = 0;
    uint32_t autonomousFullPowerSinceMs = 0;
    uint16_t autonomousLidarRefCm = 0;
    uint32_t autonomousLidarRefMs = 0;
    float autonomousTurnTargetYawRad = 0.0f;
    float autonomousTurnStartErrorRad = 0.0f;
    float autonomousTurnPolarity = 1.0f;
    uint32_t autonomousTurnStartedMs = 0;
    uint32_t autonomousDecisionMs = 0;
    uint32_t autonomousClearSinceMs = 0;

    // Streaming port of estimate_pose_from_logged_data() in scripts/map_dump_visualizer.py, run on
    // every lidar frame (the same samples that are logged). Per sample: subtract the standstill
    // offset, zero acceleration at stop points, 5-sample rolling mean, rotate by heading, 1-sigma
    // outlier filter, velocity = a * dt (not accumulated, 0 at stop points), outlier filter, then
    // trapezoid-integrate position. Statistics are running (causal) instead of whole-run, and an
    // outlier is replaced by the last accepted value instead of a neighbour average. The final
    // position outlier filter is not ported because it needs the whole run.
    constexpr float kStandardGravityMs2 = 9.80665f;
    constexpr float kOutlierSigma = 1.0f;
    constexpr uint32_t kAutonomousMapSampleMs = 400U;

    struct RunningStat
    {
        uint32_t n = 0;
        float mean = 0.0f;
        float m2 = 0.0f;

        void add(float value)
        {
            ++n;
            const float delta = value - mean;
            mean += delta / static_cast<float>(n);
            m2 += delta * (value - mean);
        }

        float stddev() const
        {
            return n > 1U ? sqrtf(m2 / static_cast<float>(n)) : 0.0f;
        }
    };

    float filterInlier(RunningStat &stat, float &lastAccepted, float value)
    {
        const float magnitude = fabsf(value);
        stat.add(magnitude);
        const float sd = stat.stddev();
        const bool inlier = (sd <= 1.0e-12f) || (fabsf(magnitude - stat.mean) <= (kOutlierSigma * sd));
        if (inlier)
        {
            lastAccepted = value;
        }
        return inlier ? value : lastAccepted;
    }

    struct PoseEstimator
    {
        static constexpr int kWindow = 5;
        static constexpr int kCalSamples = 8;

        float histAx[kWindow] = {0};
        float histAy[kWindow] = {0};
        float histHeading[kWindow] = {0};
        int histCount = 0;
        int histNext = 0;
        float bodySumX = 0.0f;
        float bodySumY = 0.0f;
        int bodyCal = 0;
        float worldSumX = 0.0f;
        float worldSumY = 0.0f;
        int worldCal = 0;
        RunningStat statAx;
        RunningStat statAy;
        RunningStat statVx;
        RunningStat statVy;
        float okAx = 0.0f;
        float okAy = 0.0f;
        float okVx = 0.0f;
        float okVy = 0.0f;
        float prevVx = 0.0f;
        float prevVy = 0.0f;
        float posX = 0.0f;
        float posY = 0.0f;
        uint32_t lastMs = 0;
        bool started = false;

        void reset()
        {
            *this = PoseEstimator();
        }

        static float meanOf(const float *values, int count)
        {
            float sum = 0.0f;
            for (int i = 0; i < count; ++i)
            {
                sum += values[i];
            }
            return sum / static_cast<float>(count);
        }

        void update(float rawAxG, float rawAyG, float yawRad, bool stopPoint, uint32_t nowMs)
        {
            float dt = 0.0f;
            if (started)
            {
                dt = static_cast<float>(nowMs - lastMs) / 1000.0f;
                dt = dt < 0.0f ? 0.0f : (dt > 2.0f ? 2.0f : dt);
            }
            started = true;
            lastMs = nowMs;

            // Standstill offset from the first samples (the robot is held still for the first scan).
            if (bodyCal < kCalSamples)
            {
                bodySumX += rawAxG;
                bodySumY += rawAyG;
                ++bodyCal;
            }
            const float axG = stopPoint ? 0.0f : (rawAxG - (bodySumX / static_cast<float>(bodyCal)));
            const float ayG = stopPoint ? 0.0f : (rawAyG - (bodySumY / static_cast<float>(bodyCal)));

            histAx[histNext] = axG;
            histAy[histNext] = ayG;
            histHeading[histNext] = yawRad;
            histNext = (histNext + 1) % kWindow;
            if (histCount < kWindow)
            {
                ++histCount;
            }

            const float axBody = meanOf(histAx, histCount) * kStandardGravityMs2;
            const float ayBody = meanOf(histAy, histCount) * kStandardGravityMs2;
            const float heading = meanOf(histHeading, histCount);

            float axWorld = (axBody * cosf(heading)) - (ayBody * sinf(heading));
            float ayWorld = (axBody * sinf(heading)) + (ayBody * cosf(heading));

            if (worldCal < kCalSamples)
            {
                worldSumX += axWorld;
                worldSumY += ayWorld;
                ++worldCal;
            }
            axWorld -= worldSumX / static_cast<float>(worldCal);
            ayWorld -= worldSumY / static_cast<float>(worldCal);
            if (stopPoint)
            {
                axWorld = 0.0f;
                ayWorld = 0.0f;
            }

            axWorld = filterInlier(statAx, okAx, axWorld);
            ayWorld = filterInlier(statAy, okAy, ayWorld);

            float vx = stopPoint ? 0.0f : (axWorld * dt);
            float vy = stopPoint ? 0.0f : (ayWorld * dt);
            vx = filterInlier(statVx, okVx, vx);
            vy = filterInlier(statVy, okVy, vy);
            if (stopPoint)
            {
                vx = 0.0f;
                vy = 0.0f;
            }

            posX += 0.5f * (prevVx + vx) * dt;
            posY += 0.5f * (prevVy + vy) * dt;
            prevVx = vx;
            prevVy = vy;
        }
    };

    PoseEstimator poseEstimator;
    float autonomousPoseX = 0.0f;
    float autonomousPoseY = 0.0f;
    uint32_t autonomousLastScanMs = 0;
    uint32_t autonomousLastMapSampleMs = 0;
    float autonomousScanYawRad = 0.0f;
    bool autonomousScanValid = false;

    // Survives a crash/watchdog reset so the next boot can report where the firmware died.
    RTC_NOINIT_ATTR uint32_t rtcCheckpoint;
    RTC_NOINIT_ATTR uint32_t rtcCheckpointMagic;
    constexpr uint32_t kCheckpointMagic = 0xC0DE5EEDU;

    void setCheckpoint(uint32_t id)
    {
        rtcCheckpoint = id;
        rtcCheckpointMagic = kCheckpointMagic;
    }

    bool isStopReferenceActive()
    {
        return stopCommandActive || autonomousObstacleScanActive;
    }

    void resetLidarToForward()
    {
        if (lidar_scan_motor::isRunning())
        {
            lidar_scan_motor::stop();
        }
        lidar_scan_motor::resetZero();
    }

    // Mirrors an event to USB serial and, when connected, to the Bluetooth logger so it lands in
    // the session log.
    void logEvent(const String &message)
    {
        Serial.println(message);
        if (serialBt.connected())
        {
            serialBt.println(message);
        }
    }

    // Free-heap snapshot: the Bluetooth stack allocates a packet for every write, so a low or
    // fragmented heap shows up here before it shows up as a dropped or stalled transfer.
    String heapSummary()
    {
        return String("[heap] free ") + ESP.getFreeHeap() + " B, largest block " + ESP.getMaxAllocHeap() + " B, lowest ever " + ESP.getMinFreeHeap() + " B";
    }

    // Real-time decision stream for autonomous mode: prints immediately whenever the chosen action
    // changes, and repeats a status line once per second while the same action continues.
    void announceAction(const char *key, const String &detail)
    {
        static char lastKey[16] = "";
        static uint32_t lastPrintMs = 0;
        const uint32_t nowMs = millis();

        if (strncmp(lastKey, key, sizeof(lastKey) - 1) != 0 || (nowMs - lastPrintMs) >= 1000U)
        {
            strncpy(lastKey, key, sizeof(lastKey) - 1);
            lastKey[sizeof(lastKey) - 1] = '\0';
            lastPrintMs = nowMs;
            logEvent(String("[AUTO ") + String((nowMs - autonomousDriveStartedMs) / 1000.0f, 1) + "s] " + detail);
        }
    }

    const char *resetReasonName(esp_reset_reason_t reason)
    {
        switch (reason)
        {
        case ESP_RST_POWERON:
            return "POWERON";
        case ESP_RST_SW:
            return "SOFTWARE";
        case ESP_RST_PANIC:
            return "PANIC (crash)";
        case ESP_RST_INT_WDT:
            return "INTERRUPT WATCHDOG";
        case ESP_RST_TASK_WDT:
            return "TASK WATCHDOG";
        case ESP_RST_WDT:
            return "OTHER WATCHDOG";
        case ESP_RST_BROWNOUT:
            return "BROWNOUT (power dip)";
        default:
            return "OTHER";
        }
    }

    float wrapAngleRad(float angle)
    {
        while (angle > kPi)
        {
            angle -= kTwoPi;
        }
        while (angle <= -kPi)
        {
            angle += kTwoPi;
        }
        return angle;
    }

    void resetAutonomousDecisionState()
    {
        autonomousTurnActive = false;
        autonomousTurnPolaritySettled = false;
        autonomousRescanAllowed = true;
        autonomousTurnPolarity = 1.0f;
        autonomousDecisionMs = 0;
        autonomousClearSinceMs = 0;
        autonomousDriveSegmentActive = false;
    }

    // Smoothed per-sample accelerometer change. Learns the stationary noise floor while the robot
    // is deliberately held still (scanning or stopped) so the motion threshold adapts.
    void updateImuMotionScore()
    {
        static float prevX = 0.0f;
        static float prevY = 0.0f;
        static float prevZ = 0.0f;
        static bool havePrev = false;

        const float x = imu.getX();
        const float y = imu.getY();
        const float z = imu.getZ();

        if (havePrev)
        {
            const float delta = fabsf(x - prevX) + fabsf(y - prevY) + fabsf(z - prevZ);
            imuMotionScore = (0.9f * imuMotionScore) + (0.1f * delta);

            if (stopCommandActive || autonomousObstacleScanActive)
            {
                imuNoiseBaseline = (0.98f * imuNoiseBaseline) + (0.02f * imuMotionScore);
            }
        }

        prevX = x;
        prevY = y;
        prevZ = z;
        havePrev = true;
    }

    // Adjusts the wheel command for the stall ramp. Returns true when the robot has had no motion
    // for kFullPowerStallMs while already at full power.
    bool applyStallRamp(int16_t &left, int16_t &right, uint16_t frontRawCm, uint32_t nowMs)
    {
        const int16_t requested = (left > right) ? left : right;

        if (!autonomousDriveSegmentActive)
        {
            autonomousDriveSegmentActive = true;
            autonomousRampPower = kRampStartPower;
            autonomousRampLastStepMs = nowMs;
            autonomousLastMotionMs = nowMs - kMotionLostMs;
            autonomousFullPowerSinceMs = 0;
            autonomousLidarRefCm = frontRawCm;
            autonomousLidarRefMs = nowMs;
        }

        // Motion = forward progress seen by the lidar: the front distance must change by at least
        // kLidarMotionCm in each kProgressWindowMs window. IMU vibration is only used when the lidar
        // has no return, because motor buzz and the lidar stepper trip it even when the robot is stalled.
        bool moving = false;
        if (frontRawCm > 0U)
        {
            if (autonomousLidarRefCm == 0U)
            {
                autonomousLidarRefCm = frontRawCm;
                autonomousLidarRefMs = nowMs;
            }
            else if ((nowMs - autonomousLidarRefMs) >= kProgressWindowMs)
            {
                const uint16_t change = (frontRawCm > autonomousLidarRefCm) ? (frontRawCm - autonomousLidarRefCm) : (autonomousLidarRefCm - frontRawCm);
                moving = change >= kLidarMotionCm;
                autonomousLidarRefCm = frontRawCm;
                autonomousLidarRefMs = nowMs;
            }
        }
        else
        {
            moving = imuMotionScore > ((imuNoiseBaseline * kImuMotionRatio) + kImuMotionMarginG);
        }

        if (moving)
        {
            autonomousLastMotionMs = nowMs;
        }

        autonomousMotionDetected = (nowMs - autonomousLastMotionMs) < kMotionLostMs;

        if ((nowMs - autonomousRampLastStepMs) >= kRampStepMs)
        {
            autonomousRampLastStepMs = nowMs;
            if (autonomousRampPower < kRampMaxPower && (!autonomousMotionDetected || autonomousRampPower < requested))
            {
                autonomousRampPower += kRampStepPower;
                if (autonomousRampPower > kRampMaxPower)
                {
                    autonomousRampPower = kRampMaxPower;
                }
            }
        }

        int16_t commanded = autonomousRampPower;
        if (autonomousMotionDetected && commanded > requested)
        {
            commanded = requested;
        }

        if (requested > 0)
        {
            left = static_cast<int16_t>((static_cast<int32_t>(left) * commanded) / requested);
            right = static_cast<int16_t>((static_cast<int32_t>(right) * commanded) / requested);
        }

        if (!autonomousMotionDetected && autonomousRampPower >= kRampMaxPower)
        {
            if (autonomousFullPowerSinceMs == 0U)
            {
                autonomousFullPowerSinceMs = nowMs;
            }
            return (nowMs - autonomousFullPowerSinceMs) >= kFullPowerStallMs;
        }

        autonomousFullPowerSinceMs = 0;
        return false;
    }

    void recordScanSample(uint16_t distanceCm)
    {
        if (distanceCm == 0)
        {
            return;
        }

        const float angle = wrapAngleRad(-static_cast<float>(lidar_scan_motor::getRelativeStepCount()) * kTwoPi / static_cast<float>(kSweepStepsPer360));
        const float binWidth = kTwoPi / static_cast<float>(kScanBins);
        int bin = static_cast<int>(lroundf((angle + kPi) / binWidth)) % kScanBins;
        if (bin < 0)
        {
            bin += kScanBins;
        }

        if (scanBinMinCm[bin] == 0 || distanceCm < scanBinMinCm[bin])
        {
            scanBinMinCm[bin] = distanceCm;
        }
    }

    // Picks the widest clear 3-bin window (about 30 degrees). The window's nearest return must be
    // at least kMinViableClearanceCm, which keeps the corridor at or above 30 cm wide. Headings
    // that point back the way we came and large turns are mildly penalised.
    bool chooseBestHeading(float &bestAngleRad, uint16_t &bestClearanceCm)
    {
        const float binWidth = kTwoPi / static_cast<float>(kScanBins);
        float bestScore = -1.0e9f;
        int bestBin = -1;

        for (int i = 0; i < kScanBins; ++i)
        {
            uint16_t windowMin = 0xFFFF;
            bool hasData = true;
            for (int k = -1; k <= 1; ++k)
            {
                const uint16_t value = scanBinMinCm[(i + k + kScanBins) % kScanBins];
                if (value == 0)
                {
                    hasData = false;
                    break;
                }
                if (value < windowMin)
                {
                    windowMin = value;
                }
            }

            if (!hasData || windowMin < kMinViableClearanceCm)
            {
                continue;
            }

            const float angle = -kPi + (static_cast<float>(i) * binWidth);
            float score = static_cast<float>(windowMin < 300U ? windowMin : 300U);
            score -= fabsf(angle) * 8.0f;

            // Prefer ground not travelled yet: penalise headings whose next 0.5 m / 1.0 m of path
            // lies in cells the robot has already driven through.
            const float worldAngle = autonomousScanYawRad + angle;
            for (int step = 1; step <= 2; ++step)
            {
                const float reachM = 0.5f * static_cast<float>(step);
                if (autonomousDriver.isVisitedArea(autonomousPoseX + (cosf(worldAngle) * reachM), autonomousPoseY + (sinf(worldAngle) * reachM)))
                {
                    score -= 120.0f;
                }
            }

            if (fabsf(angle) > 2.4f)
            {
                score -= 60.0f;
            }

            if (score > bestScore)
            {
                bestScore = score;
                bestBin = i;
                bestClearanceCm = windowMin;
            }
        }

        if (bestBin < 0)
        {
            return false;
        }

        bestAngleRad = -kPi + (static_cast<float>(bestBin) * binWidth);
        return true;
    }

    void finishAutonomousDecision()
    {
        movement::stop();
        autonomousTurnActive = false;
        autonomousDecisionMs = millis();
        autonomousRescanAllowed = false;
        autonomousClearSinceMs = 0;
        stopCommandActive = false;
        stopCommandStartedMs = 0;
    }

    void startTurnToward(float relativeAngleRad)
    {
        autonomousTurnTargetYawRad = imu.getYawRad() + relativeAngleRad;
        autonomousTurnStartErrorRad = fabsf(relativeAngleRad);
        autonomousTurnStartedMs = millis();
        autonomousTurnPolaritySettled = false;
        autonomousTurnActive = true;
        autonomousDriveSegmentActive = false;
    }

    // Closed-loop in-place turn on IMU yaw. If yaw error grows during the first 700 ms the wheel
    // polarity is flipped once, which covers a gyro mounted with the opposite sign.
    void updateAutonomousTurn()
    {
        const float error = autonomousTurnTargetYawRad - imu.getYawRad();
        const uint32_t elapsedMs = millis() - autonomousTurnStartedMs;

        if (fabsf(error) <= kTurnToleranceRad || elapsedMs >= kTurnTimeoutMs)
        {
            Serial.print("Turn finished, yaw error rad: ");
            Serial.println(error, 2);
            finishAutonomousDecision();
            return;
        }

        if (!autonomousTurnPolaritySettled && elapsedMs >= 700U)
        {
            autonomousTurnPolaritySettled = true;
            if (fabsf(error) > autonomousTurnStartErrorRad + 0.15f)
            {
                autonomousTurnPolarity = -autonomousTurnPolarity;
                Serial.println("Turn direction inverted: yaw error was growing.");
            }
        }

        const float direction = ((error > 0.0f) ? 1.0f : -1.0f) * autonomousTurnPolarity;
        const int16_t power = (fabsf(error) > 0.5f) ? 150 : 130;
        announceAction("turn", String("TURNING in place ") + ((direction > 0.0f) ? "counter-clockwise" : "clockwise") +
                                   ": yaw error " + String(error * 57.2958f, 0) + " deg, wheel power " + power);
        movement::moveDifferential(static_cast<int16_t>(-direction * power), static_cast<int16_t>(direction * power));
    }

    void startObstacleSweep()
    {
        const bool clockwise = nextLidarSweepClockwise;
        nextLidarSweepClockwise = !nextLidarSweepClockwise;
        for (int i = 0; i < kScanBins; ++i)
        {
            scanBinMinCm[i] = 0;
        }
        autonomousObstacleScanActive = true;
        autonomousRescanAllowed = false;
        autonomousDriveSegmentActive = false;
        stopCommandActive = true;
        stopCommandStartedMs = millis();
        movement::stop();
        lidar_scan_motor::startSweep360(clockwise ? 1 : -1);
        logEvent(String("Obstacle scan started: ") + (clockwise ? "clockwise" : "counterclockwise"));
    }

    // Ends the single 360 pass, picks the best heading from it and either turns toward it or,
    // if nothing is passable, flags the mission to end.
    void completeObstacleSweep()
    {
        const long stepsDone = lidar_scan_motor::getRelativeStepCount();
        lidar_scan_motor::stop();
        lidar_scan_motor::resetZero();
        autonomousObstacleScanActive = false;
        autonomousInitialScanDone = true;
        stopCommandActive = true;
        stopCommandStartedMs = millis();
        logEvent(String("Lidar sweep ended at steps ") + stepsDone + " of " + kSweepStepsPer360 +
                 ((labs(stepsDone) >= kSweepStepsPer360) ? " (full 360)" : " (STOPPED EARLY)"));

        autonomousLastScanMs = millis();
        autonomousScanYawRad = imu.getYawRad();
        autonomousScanValid = true;

        float bestAngleRad = 0.0f;
        uint16_t bestClearanceCm = 0;
        if (!chooseBestHeading(bestAngleRad, bestClearanceCm))
        {
            logEvent("[AUTO] No passable heading in this scan; turning around to back out.");
            startTurnToward(kPi);
            return;
        }

        logEvent(String("Best heading deg: ") + String(bestAngleRad * 57.2958f, 0) + " clearance cm: " + bestClearanceCm);

        if (fabsf(bestAngleRad) <= kTurnToleranceRad)
        {
            finishAutonomousDecision();
        }
        else
        {
            startTurnToward(bestAngleRad);
        }
    }

    // Inside the 10 s no-rescan window: marks the heading that just got blocked in the stored scan,
    // then picks the best remaining heading from that same scan without sweeping again.
    bool turnToAlternateHeading(uint16_t blockedDistanceCm)
    {
        if (!autonomousScanValid)
        {
            return false;
        }

        const float facing = wrapAngleRad(imu.getYawRad() - autonomousScanYawRad);
        const float binWidth = kTwoPi / static_cast<float>(kScanBins);
        int centerBin = static_cast<int>(lroundf((facing + kPi) / binWidth)) % kScanBins;
        if (centerBin < 0)
        {
            centerBin += kScanBins;
        }

        for (int k = -1; k <= 1; ++k)
        {
            const int index = (centerBin + k + kScanBins) % kScanBins;
            if (scanBinMinCm[index] == 0 || scanBinMinCm[index] > blockedDistanceCm)
            {
                scanBinMinCm[index] = blockedDistanceCm;
            }
        }

        float bestAngleRad = 0.0f;
        uint16_t bestClearanceCm = 0;
        if (!chooseBestHeading(bestAngleRad, bestClearanceCm))
        {
            return false;
        }

        const float turnRad = wrapAngleRad(bestAngleRad - facing);
        logEvent(String("[AUTO] Alternate heading from stored scan: ") + String(bestAngleRad * 57.2958f, 0) + " deg (scan frame), turning " +
                 String(turnRad * 57.2958f, 0) + " deg, clearance " + bestClearanceCm + " cm");
        startTurnToward(turnRad);
        return true;
    }

    void startAutonomousDrive(float targetDistanceMeters = kDefaultAutonomousTargetMeters)
    {
        const float timeoutSeconds = targetDistanceMeters * kAutonomousDriveTimeoutSecondsPerMeter;
        autonomousDriveStartedMs = millis();
        autonomousDriveTimeoutMs = static_cast<uint32_t>(timeoutSeconds * 1000.0f);
        autonomousDriveRunning = true;
        autonomousObstacleScanActive = false;
        autonomousInitialScanDone = false;
        resetAutonomousDecisionState();
        stopCommandActive = false;
        stopCommandStartedMs = 0;

        resetLidarToForward();
        imu.zeroYaw();
        autonomousDriver.begin(0.0f, 0.0f, imu.getYawRad());
        autonomousPoseX = 0.0f;
        autonomousPoseY = 0.0f;
        poseEstimator.reset();
        autonomousLastScanMs = 0;
        autonomousLastMapSampleMs = 0;
        autonomousScanValid = false;
        autonomousDriver.setGoal(targetDistanceMeters, kAutonomousClearanceCm, static_cast<float>(SPEED_DUTY_2), 150.0f, 4000.0f);

        if (!mapper.isSessionActive())
        {
            // RAM only: no flash writes while driving. The map is sent over Bluetooth when the run ends.
            mapper.startSession(false);
            logEvent("[AUTO] Mapping session started (RAM only, sent over Bluetooth when the run ends).");
            logEvent(heapSummary());
        }

        Serial.print("Autonomous drive started: target ");
        Serial.print(targetDistanceMeters, 1);
        Serial.print(" m, timeout ");
        Serial.print(timeoutSeconds, 0);
        Serial.println(" s");
    }

    void stopAutonomousDrive(bool goalReached = false)
    {
        if (!autonomousDriveRunning)
        {
            return;
        }

        autonomousDriveRunning = false;
        autonomousObstacleScanActive = false;
        autonomousInitialScanDone = false;
        resetAutonomousDecisionState();
        movement::stop();
        setCheckpoint(11);
        autonomousDriver.reset();
        stopCommandActive = true;
        stopCommandStartedMs = millis();
        resetLidarToForward();
        setCheckpoint(12);

        if (mapper.isSessionActive())
        {
            setCheckpoint(13);
            mapper.stopSession();
            setCheckpoint(14);
        }

        Serial.print("Autonomous map points captured: ");
        Serial.println(mapper.pointCount());
        setCheckpoint(15);
        // Tell a connected controller the run is over before the (slow) map dump starts.
        if (serialBt.connected())
        {
            serialBt.println(goalReached ? "AUTO_DRIVE_GOAL_REACHED" : "AUTO_DRIVE_STOPPED");
        }
        logEvent(String("[AUTO] Sending ") + mapper.pointCount() + " map points. " + heapSummary());
        sendMapDataOverBluetooth(serialBt, mapper);
        setCheckpoint(16);
        logEvent(String("[AUTO] Map data sent. ") + heapSummary());
        if (goalReached)
        {
            Serial.println("Autonomous drive complete: goal reached.");
        }
        else
        {
            Serial.println("Autonomous drive stopped: timeout or manual stop.");
        }
        Serial.println("Map data sent over Bluetooth.");
    }

    void executeMovement(RobotCommand command)
    {
        switch (command)
        {
        case RobotCommand::FORWARD:
            movement::moveBasic(movement::WheelDirection::FORWARD, movement::WheelDirection::FORWARD, currentSpeedDuty);
            break;
        case RobotCommand::BACKWARD:
            movement::moveBasic(movement::WheelDirection::REVERSE, movement::WheelDirection::REVERSE, currentSpeedDuty);
            break;
        case RobotCommand::TURN_LEFT:
            movement::moveBasic(movement::WheelDirection::REVERSE, movement::WheelDirection::FORWARD, currentSpeedDuty);
            break;
        case RobotCommand::TURN_RIGHT:
            movement::moveBasic(movement::WheelDirection::FORWARD, movement::WheelDirection::REVERSE, currentSpeedDuty);
            break;
        case RobotCommand::STOP:
            movement::stop();
            break;
        default:
            break;
        }
    }

    void disconnectBluetoothCleanly(Stream &reply)
    {
        if (serialBt.connected())
        {
            serialBt.disconnect();
            delay(300);
            reply.println("Bluetooth disconnected from this device.");
        }
        else
        {
            reply.println("Bluetooth not connected to a device.");
        }
    }

    void processCommand(RobotCommand command, Stream &reply)
    {
        if (command == RobotCommand::STOP)
        {
            if (!stopCommandActive)
            {
                stopCommandStartedMs = millis();
            }
            stopCommandActive = true;
        }
        else if (command == RobotCommand::FORWARD || command == RobotCommand::BACKWARD || command == RobotCommand::TURN_LEFT || command == RobotCommand::TURN_RIGHT)
        {
            stopCommandActive = false;
            stopCommandStartedMs = 0;
        }

        switch (command)
        {
        case RobotCommand::FORWARD:
        case RobotCommand::BACKWARD:
        case RobotCommand::TURN_LEFT:
        case RobotCommand::TURN_RIGHT:
        case RobotCommand::STOP:
            executeMovement(command);
            reply.print("Motion: ");
            reply.println(commandName(command));
            break;

        case RobotCommand::SPEED_1:
            currentSpeedDuty = SPEED_DUTY_1;
            reply.println("Speed level set: 1");
            break;
        case RobotCommand::SPEED_2:
            currentSpeedDuty = SPEED_DUTY_2;
            reply.println("Speed level set: 2");
            break;
        case RobotCommand::SPEED_3:
            currentSpeedDuty = SPEED_DUTY_3;
            reply.println("Speed level set: 3");
            break;

        case RobotCommand::SOUND_HAPPY:
            speaker_sounds::playHappy1();
            reply.println("Sound: happy1");
            break;
        case RobotCommand::SOUND_MAD:
            speaker_sounds::playAngry1();
            reply.println("Sound: angry1");
            break;
        case RobotCommand::SOUND_THINKING:
            speaker_sounds::playThinking();
            reply.println("Sound: thinking");
            break;
        case RobotCommand::SOUND_CURIOUS:
            speaker_sounds::playCurious1();
            reply.println("Sound: curious1");
            break;
        case RobotCommand::SOUND_SLEEPY:
            speaker_sounds::playSleepy();
            reply.println("Sound: sleepy");
            break;
        case RobotCommand::SOUND_HIGH:
            speaker_sounds::playHigh();
            reply.println("Sound: high");
            break;
        case RobotCommand::SOUND_SAD:
            speaker_sounds::playSad();
            reply.println("Sound: sad");
            break;

        case RobotCommand::MAP_TOGGLE:
            if (!mapper.isSessionActive())
            {
                if (mapper.startSession())
                {
                    stopCommandActive = false;
                    stopCommandStartedMs = 0;
                    imu.zeroYaw();
                    reply.print("Mapping started: session ");
                    reply.print(mapper.currentSessionIndex());
                    reply.print(" -> ");
                    reply.println(mapper.isRamOnly() ? "RAM only (flash nearly full)" : mapper.currentSessionPath());
                }
                else
                {
                    reply.println("Mapping start failed.");
                }
            }
            else
            {
                mapper.stopSession();
                if (mapper.isRamOnly())
                {
                    reply.println("Mapping stopped (RAM only, not saved to flash). Press P to send the map.");
                }
                else
                {
                    reply.print("Mapping stopped: session ");
                    reply.print(mapper.currentSessionIndex());
                    reply.print(" saved to ");
                    reply.println(mapper.currentSessionPath());
                }
            }
            break;

        case RobotCommand::START_SELF_DRIVE:
            if (autonomousDriveRunning)
            {
                stopAutonomousDrive(false);
                reply.println("Autonomous drive stopped.");
                reply.println("Map data sent over Bluetooth.");
            }
            else
            {
                startAutonomousDrive(kDefaultAutonomousTargetMeters);
                reply.println("Autonomous drive started: default target 5.0 m");
            }
            break;

        case RobotCommand::HELP:
            printCommandHelp(reply);
            break;

        case RobotCommand::MAP_DUMP:
            sendMapDataOverBluetooth(serialBt, mapper);
            reply.println("Map data sent over Bluetooth.");
            break;

        case RobotCommand::DISCONNECT_BLUETOOTH:
            disconnectBluetoothCleanly(reply);
            break;

        case RobotCommand::STEPPER_START:
            if (!lidar_scan_motor::isRunning())
            {
                // One 360 degree pass, alternating direction every time. The remembered direction is
                // shared with the autonomous obstacle scan.
                const bool clockwise = nextLidarSweepClockwise;
                nextLidarSweepClockwise = !nextLidarSweepClockwise;
                lidarStepCounterLocal = 0;
                lidar_scan_motor::startSweep360(clockwise ? 1 : -1);
                manualLidarSweepActive = true;
                lidarStepperEnabled = true;
                reply.print("Lidar sweep started: one 360 degree pass ");
                reply.print(clockwise ? "clockwise" : "counterclockwise");
                reply.println("; the next sweep goes the other way.");
            }
            else
            {
                reply.println("Lidar stepper already running.");
            }
            break;

        case RobotCommand::STEPPER_STOP:
            if (lidar_scan_motor::isRunning())
            {
                lidar_scan_motor::stop();
                manualLidarSweepActive = false;
                lidarStepperEnabled = false;
                reply.println("Lidar stepper stopped.");
            }
            else
            {
                reply.println("Lidar stepper already stopped.");
            }
            break;

        case RobotCommand::TELEMETRY_TOGGLE:
            telemetryStreamEnabled = !telemetryStreamEnabled;
            reply.println(telemetryStreamEnabled ? "Telemetry stream enabled." : "Telemetry stream disabled.");
            break;

        case RobotCommand::NONE:
        default:
            break;
        }
    }

    void processTextCommand(const String &rawText, Stream &reply)
    {
        String text = rawText;
        text.trim();
        if (text.length() == 0)
        {
            return;
        }

        int firstSpace = text.indexOf(' ');
        if (firstSpace >= 0)
        {
            String prefix = text.substring(0, firstSpace);
            prefix.toLowerCase();
            if (prefix == "sound")
            {
                text = text.substring(firstSpace + 1);
                text.trim();
            }
        }

        if (speaker_sounds::playSoundByName(text.c_str()))
        {
            reply.print("Sound: ");
            reply.println(text);
        }
        else
        {
            reply.print("Unknown sound: ");
            reply.println(text);
        }
    }

    // "#<left>,<right>" sets each wheel's power directly (-255..255, negative = reverse). Sent by the
    // handheld controller at joystick rate, so it is applied silently with no reply.
    void processDriveCommand(const String &text)
    {
        const int comma = text.indexOf(',');
        if (comma <= 0)
        {
            return;
        }

        const int left = constrain(text.substring(0, comma).toInt(), -255, 255);
        const int right = constrain(text.substring(comma + 1).toInt(), -255, 255);

        if (left == 0 && right == 0)
        {
            if (!stopCommandActive)
            {
                stopCommandStartedMs = millis();
            }
            stopCommandActive = true;
            movement::stop();
        }
        else
        {
            stopCommandActive = false;
            stopCommandStartedMs = 0;
            movement::moveDifferential(static_cast<int16_t>(left), static_cast<int16_t>(right));
        }
    }

    // "@auto,<metres>" starts an autonomous run (1 to 10 m); "@auto,stop" ends it and dumps the map.
    void processAutoCommand(const String &rawText, Stream &reply)
    {
        String text = rawText;
        text.trim();
        text.toLowerCase();
        if (!text.startsWith("auto,"))
        {
            reply.println("Unknown @ command.");
            return;
        }

        const String argument = text.substring(5);
        if (argument == "stop")
        {
            if (autonomousDriveRunning)
            {
                stopAutonomousDrive(false);
            }
            else
            {
                reply.println("Autonomous drive is not running.");
            }
            return;
        }

        const float meters = argument.toFloat();
        if (meters < 1.0f || meters > 10.0f)
        {
            reply.println("Autonomous distance must be 1 to 10 m.");
            return;
        }
        if (autonomousDriveRunning)
        {
            reply.println("Autonomous drive already running.");
            return;
        }

        startAutonomousDrive(meters);
        reply.print("Autonomous drive started: target ");
        reply.print(meters, 1);
        reply.println(" m");
    }

    // A '#', '!' or '@' line can arrive in several pieces, so the partly received line is kept between
    // loop passes and only acted on when its newline arrives. Without this, leftover digits and
    // letters would be read as single-key commands (for example '0' disconnects Bluetooth).
    struct LineInputState
    {
        char prefix = 0;
        String buffer;
        uint32_t startedMs = 0;
    };

    LineInputState &inputStateFor(Stream &input)
    {
        static LineInputState serialState;
        static LineInputState bleState;
        return (&input == &Serial) ? serialState : bleState;
    }

    void dispatchLine(char prefix, const String &text, Stream &reply)
    {
        if (prefix == '#')
        {
            processDriveCommand(text);
        }
        else if (prefix == '!')
        {
            processTextCommand(text, reply);
        }
        else if (prefix == '@')
        {
            processAutoCommand(text, reply);
        }
    }

    void serviceInput(Stream &input, Stream &reply)
    {
        LineInputState &state = inputStateFor(input);

        // Drop a line whose newline never arrived so it cannot swallow later commands.
        if (state.prefix != 0 && (millis() - state.startedMs) > 500U)
        {
            state.prefix = 0;
            state.buffer = "";
        }

        while (input.available() > 0)
        {
            const char c = static_cast<char>(input.read());

            if (state.prefix != 0)
            {
                if (c == '\n' || c == '\r' || c == ';')
                {
                    dispatchLine(state.prefix, state.buffer, reply);
                    state.prefix = 0;
                    state.buffer = "";
                }
                else if (state.buffer.length() < 48)
                {
                    state.buffer += c;
                }
                continue;
            }

            if (c == '#' || c == '!' || c == '@')
            {
                state.prefix = c;
                state.buffer = "";
                state.startedMs = millis();
                continue;
            }

            const RobotCommand command = parseCommand(c);
            processCommand(command, reply);
        }
    }
} // namespace

void setup()
{
    Serial.begin(115200);
    delay(300);

    Serial.print("Reset reason: ");
    Serial.println(resetReasonName(esp_reset_reason()));

    serialBt.begin(BT_DEVICE_NAME);
    Serial.println("BLE UART server ready.");
    Serial.print("BLE name: ");
    Serial.println(BT_DEVICE_NAME);

    movement::begin({RIGHT_IN1, RIGHT_IN2, LEFT_IN1, LEFT_IN2});
    movement::setDriveTrim(3, -3);
    lidar_scan_motor::begin({LIDAR_STEP_A, LIDAR_STEP_B, LIDAR_STEP_C, LIDAR_STEP_D});
    lidar_scan_motor::resetZero();
    lidar_scan_motor::stop();
    lidarStepperEnabled = false;
    lidarStepCounterUniversal = 0;
    lidarStepCounterLocal = 0;

    speaker_sounds::begin(SPEAKER_PIN);

    Wire.begin();
    if (imu.begin(Wire, 0x68))
    {
        imu.setInitialZero();
        Serial.println("MPU6050 ready and zeroed.");
    }
    else
    {
        Serial.println("MPU6050 init failed.");
    }

    if (lidar.begin(Serial2, LIDAR_RX_PIN, LIDAR_TX_PIN, 115200))
    {
        Serial.println("TF-Luna serial started.");
    }

    mapper.begin(1.8f, true, "/map_session");
    Serial.print("Map storage: ");
    Serial.print(mapper.storageReady() ? "READY " : "NOT READY ");
    Serial.println(mapper.storagePath());
    Serial.println("Mapping is OFF. Press R to start/stop recording.");

    Serial.println("MAPril baseline ready.");
    printCommandHelp(Serial);
}

void loop()
{
    setCheckpoint(1);
    serialBt.service();
    movement::update();

    // Report why the BLE link dropped: USB serial immediately, and over BLE after the next reconnect.
    static String bleDisconnectNote;
    int bleReason = 0;
    uint32_t bleLinkMs = 0;
    if (serialBt.takeDisconnectEvent(bleReason, bleLinkMs))
    {
        bleDisconnectNote = String("[BLE] client disconnected after ") + String(bleLinkMs / 1000.0f, 1) + " s: " +
                            BleSerialServer::describeDisconnect(bleReason) + " (reason 0x" + String(bleReason, HEX) + ")";
        Serial.println(bleDisconnectNote);
    }
    if (bleDisconnectNote.length() > 0 && serialBt.connected())
    {
        serialBt.println(bleDisconnectNote);
        bleDisconnectNote = "";
    }

    // Three seconds after a client connects, report the negotiated link parameters once.
    static uint32_t bleLinkUpSinceMs = 0;
    static bool bleLinkReported = false;
    if (serialBt.connected())
    {
        if (bleLinkUpSinceMs == 0)
        {
            bleLinkUpSinceMs = millis();
        }
        if (!bleLinkReported && (millis() - bleLinkUpSinceMs) > 3000U)
        {
            bleLinkReported = true;
            const String summary = serialBt.linkSummary();
            Serial.println(summary);
            serialBt.println(summary);
        }
    }
    else
    {
        bleLinkUpSinceMs = 0;
        bleLinkReported = false;
    }
    serviceInput(Serial, Serial);
    serviceInput(serialBt, serialBt);

    if (imu.update())
    {
        updateImuMotionScore();
    }
    lidar_scan_motor::update();

    // A manual sweep stops itself after one full turn; tell the client so its Stepper state resets.
    if (manualLidarSweepActive && !lidar_scan_motor::isRunning())
    {
        manualLidarSweepActive = false;
        serialBt.println("[LIDAR] sweep complete");
        Serial.println("[LIDAR] sweep complete");
    }

    if (lidar_scan_motor::isRunning())
    {
        ++lidarStepCounterUniversal;
        ++lidarStepCounterLocal;
        lidarStepperEnabled = true;
    }
    else
    {
        lidarStepperEnabled = false;
    }

    const bool lidarFrame = lidar.update();

    if (!resetReasonReported && serialBt.connected())
    {
        resetReasonReported = true;
        serialBt.print("Boot reset reason: ");
        serialBt.println(resetReasonName(esp_reset_reason()));
        if (esp_reset_reason() != ESP_RST_POWERON && rtcCheckpointMagic == kCheckpointMagic)
        {
            serialBt.print("Last checkpoint before reset: ");
            serialBt.print(rtcCheckpoint);
            serialBt.println(" (1=main loop, 11=stop entered, 12=motors+lidar stopped, 13/14=around mapper.stopSession, 15/16=around map dump)");
            rtcCheckpointMagic = 0;
        }
    }

    if (lidarFrame && autonomousObstacleScanActive)
    {
        recordScanSample(lidar.getDistanceCm());
    }

    // Same position math as the visualizer, on the same per-lidar-frame samples; this is what
    // decides whether the robot has made it x metres.
    if (lidarFrame && autonomousDriveRunning)
    {
        poseEstimator.update(imu.getX(), imu.getY(), imu.getYawRad(), isStopReferenceActive(), millis());
        autonomousPoseX = poseEstimator.posX;
        autonomousPoseY = poseEstimator.posY;
    }

    // Autonomous runs always capture to RAM, even if the storage session could not be opened.
    if (lidarFrame && (mapper.isSessionActive() || autonomousDriveRunning) &&
        (!autonomousDriveRunning || (millis() - autonomousLastMapSampleMs) >= kAutonomousMapSampleMs))
    {
        autonomousLastMapSampleMs = millis();
        const robot_map::ImuPose pose = {
            imu.getX(),
            imu.getY(),
            imu.getZ(),
            imu.getYawRad()};

        const bool stopPoint = isStopReferenceActive();
        mapper.addLidarSample(lidar.getDistanceCm(), pose, lidarStepCounterLocal, millis(), stopPoint);
    }

    autonomousDriver.updatePose(autonomousPoseX, autonomousPoseY, imu.getYawRad());

    // The run ends only on reaching x metres or after 60 * x seconds (or the stall safety below).
    if (autonomousDriveRunning && autonomousDriver.reachedGoal())
    {
        logEvent("[AUTO] GOAL REACHED: stopping and sending map data.");
        stopAutonomousDrive(true);
    }
    else if (autonomousDriveRunning && (millis() - autonomousDriveStartedMs) >= autonomousDriveTimeoutMs)
    {
        logEvent("[AUTO] TIMEOUT: stopping and sending map data.");
        stopAutonomousDrive(false);
    }

    if (autonomousDriveRunning)
    {
        if (autonomousObstacleScanActive)
        {
            movement::stop();
            const long sweepSteps = lidar_scan_motor::getRelativeStepCount();
            announceAction("scan", String("SCANNING: robot held still, lidar sweep ") + labs(sweepSteps) + " of " + kSweepStepsPer360 + " steps");
            if ((sweepSteps >= kSweepStepsPer360) || (sweepSteps <= -kSweepStepsPer360) || !lidar_scan_motor::isRunning())
            {
                completeObstacleSweep();
            }
        }
        else if (autonomousTurnActive)
        {
            updateAutonomousTurn();
        }
        else if (!autonomousInitialScanDone)
        {
            startObstacleSweep();
        }
        else
        {
            const uint16_t frontRawCm = lidar.getDistanceCm();
            const bool blocked = (frontRawCm > 0U) && (frontRawCm <= static_cast<uint16_t>(kAutonomousClearanceCm));

            if (blocked)
            {
                movement::stop();
                autonomousClearSinceMs = 0;
                autonomousDriveSegmentActive = false;
                if (!stopCommandActive)
                {
                    stopCommandActive = true;
                    stopCommandStartedMs = millis();
                }

                // No new 360 pass within 10 s of the last one. Inside that window the robot still
                // stops, then re-picks a heading from the stored scan with the blocked one removed.
                const uint32_t sinceScanMs = millis() - autonomousLastScanMs;
                if (!autonomousScanValid || sinceScanMs >= kRescanHoldoffMs)
                {
                    announceAction("blocked", String("BLOCKED: obstacle ") + frontRawCm + " cm ahead (limit " + static_cast<int>(kAutonomousClearanceCm) + " cm). Stopped, starting a new 360 scan.");
                    startObstacleSweep();
                }
                else if (turnToAlternateHeading(frontRawCm))
                {
                    logEvent(String("[AUTO] BLOCKED: obstacle ") + frontRawCm + " cm ahead, " + String(sinceScanMs / 1000.0f, 1) +
                             " s since the last scan (no-rescan window is 10 s). Stopped and turning to another heading.");
                }
                else
                {
                    announceAction("blocked", String("BLOCKED: obstacle ") + frontRawCm + " cm ahead. Stopped; no other passable heading in the stored scan, next scan in " +
                                                  ((kRescanHoldoffMs - sinceScanMs) / 1000U) + " s.");
                }
            }
            else
            {
                const uint32_t nowMs = millis();
                if (autonomousClearSinceMs == 0)
                {
                    autonomousClearSinceMs = nowMs;
                }
                else if (!autonomousRescanAllowed && (nowMs - autonomousClearSinceMs) >= kClearDriveConfirmMs)
                {
                    autonomousRescanAllowed = true;
                }

                stopCommandActive = false;
                stopCommandStartedMs = 0;

                // Distance 0 means no valid return; keep it out of the controller's blocked check.
                const float frontDistanceCm = (frontRawCm > 0U) ? static_cast<float>(frontRawCm) : 400.0f;
                const float sideDistanceCm = frontDistanceCm + kAutonomousClearanceCm;

                autonomousDriver.update(0.05f, frontDistanceCm, sideDistanceCm, sideDistanceCm, nowMs);

                int16_t leftCmd = autonomousDriver.leftPower();
                int16_t rightCmd = autonomousDriver.rightPower();

                // Base power is speed 2; ease off as the robot closes on something (down to 55 %).
                if (frontRawCm > 0U && frontRawCm < 100U)
                {
                    const float proximityScale = (static_cast<float>(frontRawCm) / 100.0f) < 0.55f ? 0.55f : (static_cast<float>(frontRawCm) / 100.0f);
                    leftCmd = static_cast<int16_t>(static_cast<float>(leftCmd) * proximityScale);
                    rightCmd = static_cast<int16_t>(static_cast<float>(rightCmd) * proximityScale);
                }
                bool stalled = false;
                if (leftCmd > 0 && rightCmd > 0)
                {
                    // Never command less than the weakest level that actually moves the robot.
                    if (leftCmd < kMinDrivePower)
                    {
                        leftCmd = kMinDrivePower;
                    }
                    if (rightCmd < kMinDrivePower)
                    {
                        rightCmd = kMinDrivePower;
                    }
                    stalled = applyStallRamp(leftCmd, rightCmd, frontRawCm, nowMs);
                }
                else
                {
                    autonomousDriveSegmentActive = false;
                }

                if (stalled)
                {
                    movement::stop();
                    logEvent(String("[AUTO] STALLED: no motion detected at full power (") + kRampMaxPower + ") for " +
                             (kFullPowerStallMs / 1000U) + " s and the lidar sees no obstacle. Stopping: something is blocking the robot.");
                    speaker_sounds::playWarning();
                    stopAutonomousDrive(false);
                }
                else
                {
                    movement::moveDifferential(leftCmd, rightCmd);
                    announceAction("drive", String("DRIVING forward: front ") + (frontRawCm > 0U ? String(frontRawCm) + " cm" : String("no return")) +
                                                ", wheels L/R " + leftCmd + "/" + rightCmd +
                                                ", ramp " + autonomousRampPower + "/" + kRampMaxPower +
                                                ", motion " + (autonomousMotionDetected ? "yes" : "NOT DETECTED") +
                                                " (imu " + String(imuMotionScore, 3) + " vs floor " + String(imuNoiseBaseline, 3) + ")" +
                                                ", travelled " + String(autonomousDriver.distanceFromStartMeters(), 2) + " of " +
                                                String(autonomousDriver.targetDistanceMeters(), 1) + " m");
                }
            }
        }
    }

    const uint32_t now = millis();
    if ((now - lastTelemetryMs) >= 300)
    {
        lastTelemetryMs = now;

        const String telemetryLine = String("IMU x=") + imu.getX() + " y=" + imu.getY() + " z=" + imu.getZ() + " yawRad=" + imu.getYawRad() + " | Lidar cm=" + lidar.getDistanceCm() + " | Map points=" + mapper.pointCount() + " | Mapping=" + (mapper.isSessionActive() ? "ON" : "OFF");

        Serial.println(telemetryLine);

        if (telemetryStreamEnabled && serialBt.connected())
        {
            serialBt.println(telemetryLine);
        }
    }
}
