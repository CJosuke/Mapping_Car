#include <Arduino.h>

#include "lidar_scan_motor.h"

namespace
{
    constexpr uint8_t LIDAR_SCAN_IN1 = 33;
    constexpr uint8_t LIDAR_SCAN_IN2 = 13;
}

void setup()
{
    Serial.begin(115200);
    delay(200);

    Serial.println("Starting lidar scan motor test...");
    lidar_scan_motor::begin({LIDAR_SCAN_IN1, LIDAR_SCAN_IN2});
}

void loop()
{
    Serial.println("Forward");
    lidar_scan_motor::moveMotor(1, 180);
    delay(1500);

    Serial.println("Reverse");
    lidar_scan_motor::moveMotor(-1, 180);
    delay(1500);

    Serial.println("Stop");
    lidar_scan_motor::stop();
    delay(1000);
}
