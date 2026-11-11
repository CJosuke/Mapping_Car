#include <Arduino.h>
#include <Wire.h>

#include "imu_mpu6050.h"
#include "lidar_scan_motor.h"
#include "lidar_tfluna.h"

namespace
{
    constexpr uint8_t I2C_SDA = 21;
    constexpr uint8_t I2C_SCL = 22;
    constexpr int8_t LIDAR_RX_PIN = 16;
    constexpr int8_t LIDAR_TX_PIN = 17;
    constexpr uint8_t LIDAR_SCAN_IN1 = 33;
    constexpr uint8_t LIDAR_SCAN_IN2 = 13;
}

ImuMpu6050 imu;
TfLunaLidar lidar;

void setup()
{
    Serial.begin(115200);
    delay(200);

    Wire.begin(I2C_SDA, I2C_SCL);
    Serial.println("Starting TF-Luna + scan motor + IMU test...");

    lidar_scan_motor::begin({LIDAR_SCAN_IN1, LIDAR_SCAN_IN2});
    lidar_scan_motor::moveMotor(1, 140);

    if (imu.begin(Wire, 0x68))
    {
        imu.setInitialZero(200);
        Serial.println("IMU ready");
    }
    else
    {
        Serial.println("IMU init failed");
    }

    if (lidar.begin(Serial2, LIDAR_RX_PIN, LIDAR_TX_PIN, 115200))
    {
        Serial.println("TF-Luna ready");
    }
    else
    {
        Serial.println("TF-Luna init failed");
    }
}

void loop()
{
    if (imu.update())
    {
        const auto axes = imu.getAxes();
        Serial.printf("IMU x=%.2f y=%.2f z=%.2f yaw=%.2fdeg\n",
                      axes.x,
                      axes.y,
                      axes.z,
                      imu.getYawRad() * 57.2958f);
    }

    if (lidar.update())
    {
        Serial.printf("Distance: %u cm | strength: %u\n",
                      lidar.getDistanceCm(),
                      lidar.getSignalStrength());
    }

    delay(200);
}
