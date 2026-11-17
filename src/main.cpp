#include <Arduino.h>
#include <BluetoothSerial.h>
#include <Wire.h>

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

    BluetoothSerial serialBt;
    ImuMpu6050 imu;
    TfLunaLidar lidar;
    robot_map::MapBuilder mapper;
    autonomous_driving::SelfDrivingController autonomousDriver;

    constexpr float kDefaultAutonomousTargetMeters = 5.0f;
    constexpr float kAutonomousClearanceCm = 30.0f;
    constexpr uint32_t kAutonomousDriveTimeoutSecondsPerMeter = 30U;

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

    void startObstacleSweep()
    {
        const bool clockwise = nextLidarSweepClockwise;
        nextLidarSweepClockwise = !nextLidarSweepClockwise;
        autonomousObstacleScanActive = true;
        stopCommandActive = true;
        stopCommandStartedMs = millis();
        movement::stop();
        lidar_scan_motor::startSweep360(clockwise ? 1 : -1);
        Serial.print("Obstacle scan started: ");
        Serial.println(clockwise ? "clockwise" : "counterclockwise");
    }

    void completeObstacleSweep()
    {
        lidar_scan_motor::stop();
        lidar_scan_motor::resetZero();
        autonomousObstacleScanActive = false;
        stopCommandActive = true;
        stopCommandStartedMs = millis();
        autonomousInitialScanDone = true;
        Serial.println("Lidar sweep complete: facing forward for next motion.");
    }

    void startAutonomousDrive(float targetDistanceMeters = kDefaultAutonomousTargetMeters)
    {
        const float timeoutSeconds = targetDistanceMeters * kAutonomousDriveTimeoutSecondsPerMeter;
        autonomousDriveStartedMs = millis();
        autonomousDriveTimeoutMs = static_cast<uint32_t>(timeoutSeconds * 1000.0f);
        autonomousDriveRunning = true;
        autonomousObstacleScanActive = false;
        autonomousInitialScanDone = false;
        stopCommandActive = false;
        stopCommandStartedMs = 0;

        resetLidarToForward();
        imu.zeroYaw();
        autonomousDriver.begin(0.0f, 0.0f, imu.getYawRad());
        autonomousDriver.setGoal(targetDistanceMeters, kAutonomousClearanceCm, 180.0f, 150.0f, 4000.0f);

        if (!mapper.isSessionActive())
        {
            const bool started = mapper.startSession();
            if (started)
            {
                Serial.print("Autonomous mapping started: session ");
                Serial.print(mapper.currentSessionIndex());
                Serial.print(" -> ");
                Serial.println(mapper.currentSessionPath());
            }
            else
            {
                Serial.println("Autonomous mapping start failed.");
            }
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
        autonomousDriver.reset();
        stopCommandActive = true;
        stopCommandStartedMs = millis();
        resetLidarToForward();

        if (mapper.isSessionActive())
        {
            mapper.stopSession();
        }

        sendMapDataOverBluetooth(serialBt, mapper);
        if (goalReached)
        {
            Serial.println("Autonomous drive complete: goal reached.");
        }
        else
        {
            Serial.println("Autonomous drive stopped: timeout or manual stop.");
        }
        Serial.println("Map data sent over Bluetooth.");

        if (serialBt.connected())
        {
            serialBt.println(goalReached ? "AUTO_DRIVE_GOAL_REACHED" : "AUTO_DRIVE_STOPPED");
        }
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
                    reply.println(mapper.currentSessionPath());
                }
                else
                {
                    reply.println("Mapping start failed.");
                }
            }
            else
            {
                mapper.stopSession();
                reply.print("Mapping stopped: session ");
                reply.print(mapper.currentSessionIndex());
                reply.print(" saved to ");
                reply.println(mapper.currentSessionPath());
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
                lidarStepCounterLocal = 0;
                lidar_scan_motor::startSweep360();
                lidarStepperEnabled = true;
                reply.println("Lidar stepper sweep started: continuous 360° forward and reverse sweep.");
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

    void serviceInput(Stream &input, Stream &reply)
    {
        while (input.available() > 0)
        {
            const char c = static_cast<char>(input.read());

            if (c == '!')
            {
                String textBuffer;
                while (input.available() > 0)
                {
                    const char next = static_cast<char>(input.read());
                    if (next == '\n' || next == '\r' || next == ';')
                    {
                        break;
                    }
                    textBuffer += next;
                }
                processTextCommand(textBuffer, reply);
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

    serialBt.begin(BT_DEVICE_NAME);
    Serial.println("Bluetooth server ready.");
    Serial.print("BT name: ");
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
    serviceInput(Serial, Serial);
    serviceInput(serialBt, serialBt);

    imu.update();
    lidar_scan_motor::update();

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

    if (lidar.update() && mapper.isSessionActive())
    {
        const robot_map::ImuPose pose = {
            imu.getX(),
            imu.getY(),
            imu.getZ(),
            imu.getYawRad()};

        const bool stopPoint = isStopReferenceActive();
        mapper.addLidarSample(lidar.getDistanceCm(), pose, lidarStepCounterLocal, millis(), stopPoint);
    }

    autonomousDriver.updatePose(imu.getX(), imu.getY(), imu.getYawRad());

    if (autonomousDriveRunning)
    {
        if (!autonomousInitialScanDone && !autonomousObstacleScanActive)
        {
            startObstacleSweep();
        }

        if (autonomousObstacleScanActive)
        {
            const long sweepSteps = lidar_scan_motor::getRelativeStepCount();
            if ((sweepSteps >= 4096L) || (sweepSteps <= -4096L))
            {
                completeObstacleSweep();
            }
        }
        else if (autonomousInitialScanDone && lidar.getDistanceCm() <= kAutonomousClearanceCm && !lidar_scan_motor::isRunning())
        {
            startObstacleSweep();
        }

        if (autonomousInitialScanDone && !autonomousObstacleScanActive)
        {
            const float frontDistanceCm = lidar.getDistanceCm();
            const float leftDistanceCm = frontDistanceCm > 0.0f ? frontDistanceCm + kAutonomousClearanceCm : (kAutonomousClearanceCm + 10.0f);
            const float rightDistanceCm = frontDistanceCm > 0.0f ? frontDistanceCm + kAutonomousClearanceCm : (kAutonomousClearanceCm + 10.0f);

            autonomousDriver.update(0.05f, frontDistanceCm, leftDistanceCm, rightDistanceCm, millis());
            movement::moveDifferential(autonomousDriver.leftPower(), autonomousDriver.rightPower());

            if (autonomousDriver.reachedGoal())
            {
                stopAutonomousDrive(true);
            }
            else if ((millis() - autonomousDriveStartedMs) >= autonomousDriveTimeoutMs)
            {
                stopAutonomousDrive(false);
            }
        }
        else if (autonomousObstacleScanActive)
        {
            movement::stop();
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
