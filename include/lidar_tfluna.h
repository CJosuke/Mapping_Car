#pragma once

#include <Arduino.h>

class TfLunaLidar
{
public:
    bool begin(HardwareSerial &serial, int8_t rxPin, int8_t txPin, uint32_t baud = 115200);
    bool update();

    uint16_t getDistanceCm() const;
    uint16_t getSignalStrength() const;
    float getTemperatureC() const;

private:
    HardwareSerial *serial_ = nullptr;
    uint16_t distanceCm_ = 0;
    uint16_t strength_ = 0;
    float temperatureC_ = 0.0f;
};
