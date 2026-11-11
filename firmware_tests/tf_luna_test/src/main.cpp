#include <Arduino.h>

#include "lidar_tfluna.h"

namespace
{
    constexpr int8_t LIDAR_RX_PIN = 16;
    constexpr int8_t LIDAR_TX_PIN = 17;
}

TfLunaLidar lidar;

void setup()
{
    Serial.begin(115200);
    delay(200);

    Serial.println("Starting TF-Luna test...");
    if (lidar.begin(Serial2, LIDAR_RX_PIN, LIDAR_TX_PIN, 115200))
    {
        Serial.println("TF-Luna initialized");
    }
    else
    {
        Serial.println("TF-Luna init failed");
    }
}

void loop()
{
    if (lidar.update())
    {
        Serial.printf("Distance: %u cm | strength: %u | temp: %.2f C\n",
                      lidar.getDistanceCm(),
                      lidar.getSignalStrength(),
                      lidar.getTemperatureC());
    }
    else
    {
        Serial.println("Waiting for TF-Luna data...");
    }

    delay(250);
}
