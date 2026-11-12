#include <Arduino.h>
#include <BluetoothSerial.h>
#include <Wire.h>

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

    constexpr int8_t LIDAR_RX_PIN = 16;
    constexpr int8_t LIDAR_TX_PIN = 17;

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

    uint8_t currentSpeedDuty = SPEED_DUTY_2;
    uint32_t lastTelemetryMs = 0;
    int32_t lidarStepCounter = 0;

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

    void processCommand(RobotCommand command, Stream &reply)
    {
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
            speaker_sounds::playHappy();
            reply.println("Sound: happy");
            break;
        case RobotCommand::SOUND_MAD:
            speaker_sounds::playMad();
            reply.println("Sound: mad");
            break;
        case RobotCommand::SOUND_THINKING:
            speaker_sounds::playThinking();
            reply.println("Sound: thinking");
            break;
        case RobotCommand::SOUND_CURIOUS:
            speaker_sounds::playCurious();
            reply.println("Sound: curious");
            break;

        case RobotCommand::MAP_TOGGLE:
            if (!mapper.isSessionActive())
            {
                if (mapper.startSession())
                {
                    lidarStepCounter = 0;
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

        case RobotCommand::HELP:
            printCommandHelp(reply);
            break;

        case RobotCommand::MAP_DUMP:
            sendMapDataOverBluetooth(serialBt, mapper);
            reply.println("Map data sent over Bluetooth.");
            break;

        case RobotCommand::NONE:
        default:
            break;
        }
    }

    void serviceInput(Stream &input, Stream &reply)
    {
        while (input.available() > 0)
        {
            const char c = static_cast<char>(input.read());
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

    movement::begin({RIGHT_IN1, RIGHT_IN2, LEFT_IN1, LEFT_IN2});
    lidar_scan_motor::begin({LIDAR_STEP_A, LIDAR_STEP_B, LIDAR_STEP_C, LIDAR_STEP_D});
    lidar_scan_motor::moveMotor(1, 160);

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
    if (lidar.update() && mapper.isSessionActive())
    {
        const robot_map::ImuPose pose = {
            imu.getX(),
            imu.getY(),
            imu.getZ(),
            imu.getYawRad()};

        mapper.addLidarSample(lidar.getDistanceCm(), pose, lidarStepCounter, millis());
        ++lidarStepCounter;
    }

    const uint32_t now = millis();
    if ((now - lastTelemetryMs) >= 300)
    {
        lastTelemetryMs = now;

        Serial.print("IMU x=");
        Serial.print(imu.getX(), 3);
        Serial.print(" y=");
        Serial.print(imu.getY(), 3);
        Serial.print(" z=");
        Serial.print(imu.getZ(), 3);
        Serial.print(" yawRad=");
        Serial.print(imu.getYawRad(), 3);
        Serial.print(" | Lidar cm=");
        Serial.print(lidar.getDistanceCm());
        Serial.print(" | Map points=");
        Serial.print(mapper.pointCount());
        Serial.print(" | Mapping=");
        Serial.println(mapper.isSessionActive() ? "ON" : "OFF");
    }
}
