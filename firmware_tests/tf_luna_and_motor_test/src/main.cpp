#include <Arduino.h>

#include "lidar_scan_motor.h"
#include "lidar_tfluna.h"

namespace
{
    constexpr int8_t LIDAR_RX_PIN = 16;
    constexpr int8_t LIDAR_TX_PIN = 17;
    constexpr uint8_t LIDAR_SCAN_IN1 = 33;
    constexpr uint8_t LIDAR_SCAN_IN2 = 13;
}

TfLunaLidar lidar;

void setup()
{
    Serial.begin(115200);
    delay(200);

    Serial.println("Starting TF-Luna + scan motor test...");
    lidar_scan_motor::begin({LIDAR_SCAN_IN1, LIDAR_SCAN_IN2});
    if (!lidar.begin(Serial2, LIDAR_RX_PIN, LIDAR_TX_PIN, 115200))
    {
        Serial.println("TF-Luna init failed");
    }
}

void loop()
{
    Serial.println("Motor forward");
    lidar_scan_motor::moveMotor(1, 180);
    delay(1000);

    if (lidar.update())
    {
        Serial.printf("Distance: %u cm | strength: %u | temp: %.2f C\n",
                      lidar.getDistanceCm(),
                      lidar.getSignalStrength(),
                      lidar.getTemperatureC());
    }

    Serial.println("Motor reverse");
    lidar_scan_motor::moveMotor(-1, 180);
    delay(1000);

    if (lidar.update())
    {
        Serial.printf("Distance: %u cm | strength: %u | temp: %.2f C\n",
                      lidar.getDistanceCm(),
                      lidar.getSignalStrength(),
                      lidar.getTemperatureC());
    }

    Serial.println("Motor stop");
    lidar_scan_motor::stop();
    delay(1000);
}
