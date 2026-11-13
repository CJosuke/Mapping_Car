#include <Arduino.h>
#include <Wire.h>

#include "imu_mpu6050.h"

namespace
{
    constexpr uint8_t I2C_SDA = 21;
    constexpr uint8_t I2C_SCL = 22;
} // namespace

ImuMpu6050 imu;

void setup()
{
    Serial.begin(115200);
    delay(200);

    Wire.begin(I2C_SDA, I2C_SCL);
    Serial.println("Starting MPU6050 test...");

    if (imu.begin(Wire, 0x68))
    {
        imu.setInitialZero(200);
        Serial.println("IMU ready.");
    }
    else
    {
        Serial.println("IMU init failed.");
    }
}

void loop()
{
    if (imu.update())
    {
        const auto axes = imu.getAxes();
        Serial.printf("X=%.2f Y=%.2f Z=%.2f Yaw=%.2f deg/s=%.2f\n",
                      axes.x,
                      axes.y,
                      axes.z,
                      imu.getYawRad() * 57.2958f,
                      imu.getGyroZDegPerSec());
    }
    else
    {
        Serial.println("IMU update failed.");
    }

    delay(100);
}
